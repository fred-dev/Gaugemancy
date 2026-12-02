// hw787_demo: menu + live IMU display on the HW-787AB OLED.
//
//   Bus (4 wires, 400 kHz): SSD1306 OLED 0x3C · ATtiny1616 seesaw 0x49 (knob + buttons)
//                           · LSM6DS3TR-C 0x6A (accel + gyro)
//
// Live view:  turn knob = change view (numbers / bars / graph / tilt)
//             PUSH      = zero the gyro (hold still)        CONFIRM = settings menu
//             BACK      = pause / resume the display
// Menu:       turn = move · CONFIRM = edit / do · BACK = leave (edit) / back to live (list)
//             Edits apply immediately; settings are saved on leaving the menu.
//
// Start-up: a HARDWARE CHECK screen (OLED / knob board + firmware / IMU, hostname, IP), then live.
//
// Options: --seconds N   --quiet   --info   --bus /dev/i2c-1   --config FILE
//          --check        one-shot hardware check on the OLED + stdout; exit 0 = PASS, 3 = FAIL
//          --script "C,R+2,C,R+1,S,W500,B,B,Q"  (scripted input for tests; S = snapshot)
//          --snap-dir DIR (where S writes snap_NN.pbm)

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "HW787Input.h"
#include "I2CBus.h"
#include "LSM6DS3TRC.h"
#include "SSD1306.h"
#include "Seesaw.h"

namespace {

volatile std::sig_atomic_t g_stop = 0;
void onSignal(int) { g_stop = 1; }

double nowS() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

std::string fmt(const char* f, ...) {
    char b[96];
    va_list ap;
    va_start(ap, f);
    std::vsnprintf(b, sizeof(b), f, ap);
    va_end(ap);
    return b;
}

constexpr char DEG = 0x7F;   // degree sign in Font5x7

// ------------------------------------------------------------------ settings
enum SettingId { ACC_RANGE, GYRO_RANGE, RATE, ACC_LPF, SMOOTH, GRAPH_CH, CONTRAST, KNOB_DIR, VIEW, NUM_SETTINGS };

struct Setting {
    const char* key;      // config-file key
    const char* label;    // menu label (<= 11 chars)
    std::vector<std::string> values;
    int value;
    bool inMenu;
};

std::vector<Setting> makeSettings() {
    return {
        {"accel_range", "Accel range", {"2g", "4g", "8g", "16g"}, 1, true},
        {"gyro_range", "Gyro range", {"125dps", "250dps", "500dps", "1000dps", "2000dps"}, 2, true},
        {"rate", "Data rate", {"12.5Hz", "26Hz", "52Hz", "104Hz", "208Hz", "416Hz", "833Hz", "1660Hz"}, 3, true},
        {"accel_lpf", "Accel LPF", {"off", "ODR/9", "ODR/50", "ODR/100", "ODR/400"}, 0, true},
        {"smoothing", "Smoothing", {"off", "light", "medium", "heavy"}, 0, true},
        {"graph", "Graph", {"accel X", "accel Y", "accel Z", "gyro X", "gyro Y", "gyro Z", "|accel|"}, 5, true},
        {"contrast", "Contrast", {"low", "medium", "high", "max"}, 2, true},
        {"knob", "Knob dir", {"normal", "reverse"}, 0, true},
        {"view", "View", {"NUMBERS", "BARS", "GRAPH", "TILT"}, 0, false},
    };
}

constexpr float kSmoothAlpha[] = {1.0f, 0.5f, 0.25f, 0.1f};
constexpr uint8_t kContrast[] = {0x10, 0x50, 0xA0, 0xFF};

bool loadSettings(const std::string& path, std::vector<Setting>& s) {
    std::ifstream f(path);
    if (!f) return false;
    std::string line;
    while (std::getline(f, line)) {
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq);
        int v = std::atoi(line.c_str() + eq + 1);
        for (auto& st : s)
            if (k == st.key && v >= 0 && v < static_cast<int>(st.values.size())) st.value = v;
    }
    return true;
}

bool saveSettings(const std::string& path, const std::vector<Setting>& s) {
    std::ofstream f(path);
    if (!f) return false;
    for (const auto& st : s) f << st.key << '=' << st.value << '\n';
    return true;
}

// ------------------------------------------------------------------ scripted input (tests)
struct Script {
    std::vector<std::string> tokens;
    size_t idx = 0;
    double waitUntil = 0;
    bool snapshot = false;
    bool quit = false;

    void parse(const std::string& s) {
        std::stringstream ss(s);
        std::string t;
        while (std::getline(ss, t, ',')) if (!t.empty()) tokens.push_back(t);
    }
    // Merges the next scripted action into ev. One action per frame.
    void step(InputEvents& ev, double now) {
        snapshot = false;
        if (idx >= tokens.size() || now < waitUntil) return;
        const std::string& t = tokens[idx++];
        switch (t[0]) {
            case 'R': ev.turns += std::atoi(t.c_str() + 1); break;
            case 'C': ev.confirm = true; break;
            case 'B': ev.back = true; break;
            case 'P': ev.push = true; break;
            case 'S': snapshot = true; break;
            case 'W': waitUntil = now + std::atof(t.c_str() + 1) / 1000.0; break;
            case 'Q': quit = true; break;
            default: break;
        }
    }
};

// ------------------------------------------------------------------ the app
class App {
public:
    App(I2CBus& bus, const std::string& cfgPath)
        : oled_(bus), ss_(bus), input_(ss_), imu_(bus), settings_(makeSettings()), cfgPath_(cfgPath) {}

    // Start-up hardware check, shown on the OLED (handy when testing new builds).
    // Returns false only if the OLED itself is missing (then nothing can be shown).
    // Missing knob board / IMU: keeps retrying every second until they appear.
    // --check: one attempt, leave the result on screen, optional snapshot; true if all present.
    bool checkOnce(const std::string& snapPath) {
        if (!oled_.begin()) { std::printf("check: OLED MISSING\n"); return false; }
        loadSettings(cfgPath_, settings_);
        oled_.setContrast(kContrast[val(CONTRAST)]);
        const bool knobOk = ss_.begin() && input_.begin();
        bool imuOk = imu_.begin();
        if (!imuOk) { imu_.setAddress(0x6B); imuOk = imu_.begin(); }
        const bool fwOk = knobOk && ss_.productCode() == 7870;
        drawCheck(knobOk, fwOk, imuOk);
        oled_.fillRect(0, 56, 128, 8, false);
        oled_.text(0, 57, knobOk && fwOk && imuOk ? "PASS" : "FAIL");
        oled_.display();
        if (!snapPath.empty()) oled_.savePBM(snapPath);
        std::printf("check: OLED ok | knob %s (product %u) | IMU %s -> %s\n",
                    knobOk ? "ok" : "MISSING", knobOk ? ss_.productCode() : 0,
                    imuOk ? (imu_.address() == 0x6A ? "ok 0x6A" : "ok 0x6B") : "MISSING",
                    knobOk && fwOk && imuOk ? "PASS" : "FAIL");
        return knobOk && fwOk && imuOk;
    }

    bool begin(double holdSecs) {
        if (!oled_.begin()) { std::fprintf(stderr, "OLED 0x3C: not responding\n"); return false; }
        loadSettings(cfgPath_, settings_);
        oled_.setContrast(kContrast[val(CONTRAST)]);
        bool knobOk = false, imuOk = false, printed = false;
        for (int attempt = 0; !g_stop; ++attempt) {
            if (!knobOk) knobOk = ss_.begin() && input_.begin();
            if (!imuOk) {
                imu_.setAddress(attempt % 2 ? 0x6B : 0x6A);   // Adafruit default 0x6A, DO high = 0x6B
                imuOk = imu_.begin();
            }
            const bool fwOk = knobOk && ss_.productCode() == 7870;
            drawCheck(knobOk, fwOk, imuOk);
            oled_.display();
            if ((knobOk && imuOk) || !printed || attempt % 10 == 0) {
                std::printf("check: OLED ok | knob %s (product %u) | IMU %s\n",
                            knobOk ? "ok" : "MISSING", knobOk ? ss_.productCode() : 0,
                            imuOk ? (imu_.address() == 0x6A ? "ok 0x6A" : "ok 0x6B") : "MISSING");
                std::fflush(stdout);
                printed = true;
            }
            if (knobOk && imuOk) break;
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
        // Hold the check screen so it can be read; any button skips.
        for (double end = nowS() + holdSecs; nowS() < end && !g_stop;) {
            InputEvents ev;
            if (input_.poll(ev) && (ev.push || ev.confirm || ev.back)) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(30));
        }
        apply();
        toast("turn=view CONFIRM=menu", 3.0);
        return true;
    }

    void run(double seconds, bool quiet, Script& script, const std::string& snapDir) {
        const double t0 = nowS();
        double lastFrame = t0, lastPrint = t0;
        int frames = 0, snapN = 0;
        while (!g_stop && (seconds <= 0 || nowS() - t0 < seconds)) {
            const double now = nowS();
            const float dt = static_cast<float>(now - lastFrame);
            lastFrame = now;

            InputEvents ev;
            if (!input_.poll(ev)) ++busErrors_;
            script.step(ev, now);
            if (script.quit) break;

            readImu(dt);
            handle(ev);
            render(now);
            if (!oled_.display()) ++busErrors_;
            if (script.snapshot && !snapDir.empty())
                oled_.savePBM(fmt("%s/snap_%02d.pbm", snapDir.c_str(), snapN++));

            ++frames;
            if (now - lastPrint >= 1.0) {
                fps_ = frames / static_cast<float>(now - lastPrint);
                frames = 0;
                lastPrint = now;
                if (!quiet)
                    std::printf("%-7s a=(%+.3f %+.3f %+.3f)g g=(%+7.2f %+7.2f %+7.2f)dps T=%.1fC fps=%.0f err=%d\n",
                                viewName(), s_.ax, s_.ay, s_.az, s_.gx, s_.gy, s_.gz, s_.tempC, fps_, busErrors_);
                std::fflush(stdout);
            }
            const double spare = 1.0 / 30.0 - (nowS() - now);   // ~30 fps
            if (spare > 0) std::this_thread::sleep_for(std::chrono::duration<double>(spare));
        }
        saveSettings(cfgPath_, settings_);
        oled_.clear();
        oled_.text(22, 28, "demo stopped");
        oled_.display();
    }

private:
    enum class Mode { Live, Menu, Edit };

    int& val(SettingId id) { return settings_[id].value; }
    const char* viewName() const { return settings_[VIEW].values[settings_[VIEW].value].c_str(); }

    void apply() {
        LSM6DS3TRC::Config c;
        c.accelRange = static_cast<LSM6DS3TRC::AccelRange>(val(ACC_RANGE));
        c.gyroRange = static_cast<LSM6DS3TRC::GyroRange>(val(GYRO_RANGE));
        c.rate = static_cast<LSM6DS3TRC::Rate>(val(RATE));
        c.accelFilter = static_cast<LSM6DS3TRC::AccelFilter>(val(ACC_LPF));
        if (!imu_.configure(c)) ++busErrors_;
        oled_.setContrast(kContrast[val(CONTRAST)]);
        input_.setReversed(val(KNOB_DIR) == 1);
    }

    void toast(const std::string& msg, double secs = 1.5) { toast_ = msg; toastUntil_ = nowS() + secs; }

    // ---- sensor
    void readImu(float dt) {
        LSM6DS3TRC::Sample raw;
        if (!imu_.read(raw)) { ++busErrors_; return; }
        raw.gx -= bias_[0]; raw.gy -= bias_[1]; raw.gz -= bias_[2];
        const float a = kSmoothAlpha[val(SMOOTH)];
        auto ema = [a](float& acc, float x) { acc += a * (x - acc); };
        ema(s_.ax, raw.ax); ema(s_.ay, raw.ay); ema(s_.az, raw.az);
        ema(s_.gx, raw.gx); ema(s_.gy, raw.gy); ema(s_.gz, raw.gz);
        s_.tempC = raw.tempC;

        // Complementary filter: gyro for fast changes, accel (gravity) to cancel drift.
        if (dt > 0 && dt < 0.5f) {
            const float accRoll = std::atan2(s_.ay, s_.az) * 57.2958f;
            const float accPitch = std::atan2(-s_.ax, std::sqrt(s_.ay * s_.ay + s_.az * s_.az)) * 57.2958f;
            roll_ = 0.98f * (roll_ + s_.gx * dt) + 0.02f * accRoll;
            pitch_ = 0.98f * (pitch_ + s_.gy * dt) + 0.02f * accPitch;
            yaw_ += s_.gz * dt;   // no magnetometer: drifts slowly
        }
        if (histChannel_ != val(GRAPH_CH)) {          // new channel (or first sample): prime history
            histChannel_ = val(GRAPH_CH);
            std::fill(std::begin(hist_), std::end(hist_), channel(histChannel_));
        }
        if (!paused_) {
            hist_[histHead_] = channel(histChannel_);
            histHead_ = (histHead_ + 1) % kHist;
        }
    }

    float channel(int ch) const {
        switch (ch) {
            case 0: return s_.ax; case 1: return s_.ay; case 2: return s_.az;
            case 3: return s_.gx; case 4: return s_.gy; case 5: return s_.gz;
            default: return std::sqrt(s_.ax * s_.ax + s_.ay * s_.ay + s_.az * s_.az);
        }
    }

    void calibrateGyro() {
        const float hz = LSM6DS3TRC::rateHz(imu_.config().rate);
        const double interval = std::max(1.0 / hz, 0.005);
        const int n = 60;
        float sum[3] = {0, 0, 0};
        int got = 0;
        for (int i = 0; i < n && !g_stop; ++i) {
            LSM6DS3TRC::Sample r;
            if (imu_.read(r)) { sum[0] += r.gx; sum[1] += r.gy; sum[2] += r.gz; ++got; }
            if (i % 6 == 0) {
                oled_.clear();
                header("ZERO GYRO");
                oled_.text(10, 22, "hold still...");
                oled_.rect(10, 40, 108, 10);
                oled_.fillRect(12, 42, 104 * (i + 1) / n, 6);
                oled_.display();
            }
            std::this_thread::sleep_for(std::chrono::duration<double>(interval));
        }
        if (got) for (int k = 0; k < 3; ++k) bias_[k] = sum[k] / got;
        yaw_ = 0;
        toast(fmt("gyro zeroed (%d)", got));
        std::printf("gyro bias = (%+.3f %+.3f %+.3f) dps from %d samples\n", bias_[0], bias_[1], bias_[2], got);
    }

    // ---- input
    static constexpr int kActions = 3;   // menu actions after the settings
    int menuCount() const {
        int n = 0;
        for (const auto& s : settings_) n += s.inMenu;
        return n + kActions;
    }

    void handle(const InputEvents& ev) {
        switch (mode_) {
            case Mode::Live:
                if (ev.turns) {
                    int v = (val(VIEW) + ev.turns) % 4;
                    val(VIEW) = v < 0 ? v + 4 : v;
                }
                if (ev.push) calibrateGyro();
                if (ev.confirm) { mode_ = Mode::Menu; cursor_ = 0; top_ = 0; }
                if (ev.back) { paused_ = !paused_; toast(paused_ ? "paused" : "running", 1.0); }
                break;
            case Mode::Menu:
                if (ev.turns) cursor_ = std::clamp(cursor_ + ev.turns, 0, menuCount() - 1);
                if (ev.back) leaveMenu();
                else if (ev.confirm) {
                    if (cursor_ < NUM_SETTINGS - 1) mode_ = Mode::Edit;        // settings (VIEW is last, hidden)
                    else if (cursor_ == NUM_SETTINGS - 1) { calibrateGyro(); }  // action: zero gyro
                    else if (cursor_ == NUM_SETTINGS) { showCheck(); }          // action: hardware check
                    else leaveMenu();                                           // action: back to live
                }
                break;
            case Mode::Edit:
                if (ev.turns) {
                    Setting& s = settings_[cursor_];
                    s.value = std::clamp(s.value + ev.turns, 0, static_cast<int>(s.values.size()) - 1);
                    apply();
                }
                if (ev.confirm || ev.back) mode_ = Mode::Menu;
                break;
        }
    }

    void leaveMenu() {
        mode_ = Mode::Live;
        toast(saveSettings(cfgPath_, settings_) ? "settings saved" : "save failed!");
    }

    // ---- drawing
    void header(const std::string& title, const std::string& right = "") {
        oled_.fillRect(0, 0, 128, 9);
        oled_.text(2, 1, title, false);
        if (!right.empty()) oled_.text(126 - SSD1306::textWidth(right), 1, right, false);
    }

    void render(double now) {
        oled_.clear();
        if (mode_ == Mode::Live) {
            const std::string rate = settings_[RATE].values[val(RATE)];
            switch (val(VIEW)) {
                case 0: header("NUMBERS", rate); drawNumbers(); break;
                case 1: header("BARS", rate); drawBars(); break;
                case 2: header("GRAPH", settings_[GRAPH_CH].values[val(GRAPH_CH)]); drawGraph(); break;
                default: header("TILT", "PUSH=zero"); drawTilt(); break;
            }
            if (paused_) { oled_.fillRect(100, 10, 28, 9, false); oled_.text(102, 11, "||"); }
        } else {
            drawMenu();
        }
        if (now < toastUntil_) {
            const int w = SSD1306::textWidth(toast_) + 6;
            const int x = (128 - w) / 2;
            oled_.fillRect(x, 53, w, 11, false);
            oled_.fillRect(x + 1, 54, w - 2, 10);
            oled_.text(x + 3, 56, toast_, false);
        }
    }

    // Menu action: re-probe the devices and show the check screen until a button (max 10 s).
    void showCheck() {
        uint32_t bits = 0;
        const bool knobOk = ss_.digitalReadBulk(bits);
        const bool imuOk = imu_.whoAmI() == 0x6A;
        for (double end = nowS() + 10.0; nowS() < end && !g_stop;) {
            drawCheck(knobOk, ss_.productCode() == 7870, imuOk);
            oled_.fillRect(0, 56, 128, 8, false);
            oled_.text(0, 57, "any button = back");
            oled_.display();
            InputEvents ev;
            if (input_.poll(ev) && (ev.push || ev.confirm || ev.back)) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }

    void drawCheck(bool knobOk, bool fwOk, bool imuOk) {
        oled_.clear();
        header("HARDWARE CHECK");
        auto row = [&](int y, const char* name, const char* addr, bool ok, const std::string& note) {
            oled_.text(0, y, fmt("%-5s %s", name, addr));
            if (ok) oled_.text(66, y, "OK " + note);
            else { oled_.fillRect(64, y - 1, 64, 9); oled_.text(66, y, note.empty() ? "MISSING" : note, false); }
        };
        row(11, "OLED", "0x3C", true, "");
        row(20, "KNOB", "0x49", knobOk && fwOk, knobOk && !fwOk ? fmt("FW %u?", ss_.productCode()) : "");
        row(29, "IMU", imuOk ? (imu_.address() == 0x6B ? "0x6B" : "0x6A") : "0x6A", imuOk, "");
        oled_.text(0, 39, hostName());
        oled_.text(0, 48, ipAddress());
        oled_.text(0, 57, knobOk && imuOk ? "starting..." : "waiting for devices");
    }

    static std::string hostName() {
        char h[64] = {};
        ::gethostname(h, sizeof(h) - 1);
        return h;
    }

    static std::string ipAddress() {
        std::string ip = "no network";
        ifaddrs* list = nullptr;
        if (::getifaddrs(&list) != 0) return ip;
        for (ifaddrs* i = list; i; i = i->ifa_next) {
            if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET || (i->ifa_flags & IFF_LOOPBACK)) continue;
            char b[INET_ADDRSTRLEN];
            ::inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in*>(i->ifa_addr)->sin_addr, b, sizeof(b));
            ip = b;
            break;
        }
        ::freeifaddrs(list);
        return ip;
    }

    void drawNumbers() {
        oled_.text(0, 11, "   accel(g) gyro(dps)");
        const char* axes = "XYZ";
        const float a[3] = {s_.ax, s_.ay, s_.az}, g[3] = {s_.gx, s_.gy, s_.gz};
        for (int i = 0; i < 3; ++i)
            oled_.text(0, 21 + i * 9, fmt("%c  %+7.3f  %+8.2f", axes[i], a[i], g[i]));
        oled_.text(0, 48, fmt("|a| %5.3fg   %4.1f%cC", channel(6), s_.tempC, DEG));
        oled_.text(0, 57, fmt("%2.0ffps  %s %s", fps_, settings_[ACC_RANGE].values[val(ACC_RANGE)].c_str(),
                              settings_[GYRO_RANGE].values[val(GYRO_RANGE)].c_str()));
    }

    void drawBars() {
        const float afs = LSM6DS3TRC::accelFullScale(imu_.config().accelRange);
        const float gfs = LSM6DS3TRC::gyroFullScale(imu_.config().gyroRange);
        const char* labels[6] = {"aX", "aY", "aZ", "gX", "gY", "gZ"};
        const float v[6] = {s_.ax / afs, s_.ay / afs, s_.az / afs, s_.gx / gfs, s_.gy / gfs, s_.gz / gfs};
        const int cx = 71, half = 55;
        for (int i = 0; i < 6; ++i) {
            const int y = 11 + i * 9;
            oled_.text(0, y, labels[i]);
            oled_.vline(cx, y - 1, 9);
            const int len = static_cast<int>(std::clamp(v[i], -1.0f, 1.0f) * half);
            if (len >= 0) oled_.fillRect(cx, y + 1, len + 1, 5);
            else oled_.fillRect(cx + len, y + 1, -len + 1, 5);
            oled_.pixel(cx - half, y + 3); oled_.pixel(cx + half, y + 3);   // full-scale ticks
        }
    }

    void drawGraph() {
        float lo = 1e9f, hi = -1e9f;
        for (float v : hist_) { lo = std::min(lo, v); hi = std::max(hi, v); }
        const bool gyro = val(GRAPH_CH) >= 3 && val(GRAPH_CH) <= 5;
        const float minSpan = gyro ? 4.0f : 0.1f;
        if (hi - lo < minSpan) { const float m = (hi + lo) / 2; lo = m - minSpan / 2; hi = m + minSpan / 2; }
        const int top = 18, bottom = 63, h = bottom - top;
        auto yOf = [&](float v) { return bottom - static_cast<int>((v - lo) / (hi - lo) * h + 0.5f); };
        if (lo < 0 && hi > 0) for (int x = 0; x < 128; x += 4) oled_.pixel(x, yOf(0));   // dotted zero line
        int py = yOf(hist_[histHead_]);
        for (int x = 1; x < kHist; ++x) {
            const int y = yOf(hist_[(histHead_ + x) % kHist]);
            oled_.line(x - 1, py, x, y);
            py = y;
        }
        const float last = hist_[(histHead_ + kHist - 1) % kHist];
        oled_.text(0, 10, gyro ? fmt("%+.1fdps", last) : fmt("%+.3fg", last));
        const std::string range = gyro ? fmt("%.0f..%.0f", lo, hi) : fmt("%.2f..%.2f", lo, hi);
        oled_.text(128 - SSD1306::textWidth(range), 10, range);
    }

    void drawTilt() {
        const int cx = 30, cy = 37, r = 24;
        oled_.circle(cx, cy, r);
        oled_.circle(cx, cy, 6);
        oled_.hline(cx - r, cy, 2 * r + 1); oled_.vline(cx, cy - r, 2 * r + 1);
        // bubble: moves like a spirit level (+/-45 degrees = edge)
        const float bx = std::clamp(-roll_ / 45.0f, -1.0f, 1.0f) * (r - 4);
        const float by = std::clamp(pitch_ / 45.0f, -1.0f, 1.0f) * (r - 4);
        oled_.fillCircle(cx + static_cast<int>(bx), cy + static_cast<int>(by), 3);
        oled_.text(56, 13, fmt("roll %+6.1f%c", roll_, DEG));
        oled_.text(56, 23, fmt("pitch%+6.1f%c", pitch_, DEG));
        oled_.text(56, 33, fmt("yaw  %+6.1f%c", yaw_, DEG));
        oled_.text(56, 45, "yaw = gyro");
        oled_.text(56, 54, "only: drifts");
    }

    void drawMenu() {
        header(mode_ == Mode::Edit ? "EDIT" : "SETTINGS", mode_ == Mode::Edit ? "turn/CONF" : "BACK=exit");
        const int rows = 6, n = menuCount();
        if (cursor_ < top_) top_ = cursor_;
        if (cursor_ >= top_ + rows) top_ = cursor_ - rows + 1;
        for (int i = top_; i < std::min(n, top_ + rows); ++i) {
            const int y = 10 + (i - top_) * 9;
            const bool sel = i == cursor_;
            std::string label, value;
            if (i < NUM_SETTINGS - 1) {
                label = settings_[i].label;
                value = settings_[i].values[settings_[i].value];
                if (sel && mode_ == Mode::Edit) value = "<" + value + ">";
            } else {
                label = (i == NUM_SETTINGS - 1) ? "Zero gyro now"
                      : (i == NUM_SETTINGS)     ? "Hardware check"
                                                : "Back to live";
            }
            if (sel) oled_.fillRect(0, y - 1, 128, 9);
            oled_.text(2, y, label, !sel);
            if (!value.empty()) oled_.text(126 - SSD1306::textWidth(value), y, value, !sel);
        }
        // scroll bar
        if (n > rows) {
            const int barH = 54 * rows / n, barY = 10 + (54 - barH) * top_ / (n - rows);
            oled_.vline(127, barY, barH, mode_ != Mode::Edit);
        }
    }

    SSD1306 oled_;
    Seesaw ss_;
    HW787Input input_;
    LSM6DS3TRC imu_;
    std::vector<Setting> settings_;
    std::string cfgPath_;

    Mode mode_ = Mode::Live;
    int cursor_ = 0, top_ = 0;
    bool paused_ = false;
    LSM6DS3TRC::Sample s_{};
    float bias_[3] = {0, 0, 0};
    float roll_ = 0, pitch_ = 0, yaw_ = 0;
    static constexpr int kHist = 128;
    float hist_[kHist] = {};
    int histHead_ = 0;
    int histChannel_ = -1;
    float fps_ = 0;
    int busErrors_ = 0;
    std::string toast_;
    double toastUntil_ = 0;
};

}  // namespace

int main(int argc, char** argv) {
    std::string busDev = "/dev/i2c-1", script, snapDir;
    const char* home = std::getenv("HOME");
    std::string cfg = std::string(home ? home : ".") + "/.hw787_demo.conf";
    double seconds = 0;
    bool quiet = false, infoOnly = false, checkOnly = false;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        if (a == "--seconds") seconds = std::atof(next().c_str());
        else if (a == "--quiet") quiet = true;
        else if (a == "--info") infoOnly = true;
        else if (a == "--check") checkOnly = true;
        else if (a == "--bus") busDev = next();
        else if (a == "--config") cfg = next();
        else if (a == "--script") script = next();
        else if (a == "--snap-dir") snapDir = next();
        else { std::fprintf(stderr, "unknown option %s (see top of main.cpp)\n", a.c_str()); return 2; }
    }

    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);

    I2CBus bus(busDev);
    if (!bus.isOpen()) { std::perror(busDev.c_str()); return 1; }
    if (infoOnly) {
        for (uint8_t addr : {0x3C, 0x49, 0x6A, 0x6B})
            std::printf("0x%02X %s\n", addr, bus.probe(addr) ? "present" : "-");
    }

    if (infoOnly) return 0;

    App app(bus, cfg);
    if (checkOnly) return app.checkOnce(snapDir.empty() ? "" : snapDir + "/check.pbm") ? 0 : 3;
    if (!app.begin(script.empty() ? 3.0 : 0.0)) return 1;   // no OLED: exit (systemd retries)
    if (g_stop) return 0;

    Script sc;
    sc.parse(script);
    app.run(seconds, quiet, sc, snapDir);
    return 0;
}
