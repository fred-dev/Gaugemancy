#include "I2cPanel.h"

#include "i2c/I2cBus.h"
#include "i2c/KnobBoard.h"
#include "i2c/Lsm6ds3trc.h"
#include "i2c/Ssd1306.h"

#include <algorithm>
#include <chrono>
#include <cstring>

#if defined(__linux__)
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace gm {

namespace {
using Clock = std::chrono::steady_clock;
constexpr auto kTick = std::chrono::milliseconds(5);
constexpr int kKnobEveryTicks = 4;        // 20 ms
constexpr int kRetryEveryTicks = 400;     // 2 s
constexpr int kStatsEveryTicks = 200;     // 1 s
constexpr uint8_t kContrast[5] = { 0x01, 0x18, 0x50, 0xCF, 0xFF };

void lowerThreadPriority() {
#if defined(__linux__)
	// Below the control loop and far below audio: the bus is slow, not urgent.
	setpriority(PRIO_PROCESS, static_cast<id_t>(syscall(SYS_gettid)), 5);
#endif
}
} // namespace

struct I2cPanel::Devices {
	I2cBus bus;
	std::unique_ptr<Ssd1306> screen;
	std::unique_ptr<KnobBoard> knob;
	std::unique_ptr<Lsm6ds3trc> imu;
	bool screenOk = false;
	bool knobOk = false;
	bool imuOk = false;
	uint16_t knobProduct = 0;

	MonoCanvas::Bytes shown {};   ///< what the screen shows now
	MonoCanvas::Bytes pending {}; ///< latest picture from the control thread
	int nextPage = 0;
	bool appliedOn = true;
	int appliedBrightness = -1;
	bool appliedFlip = false;

	int imuEveryTicks = 2;
	uint64_t tick = 0;
	uint32_t errors = 0;
	uint32_t imuReads = 0;
	uint32_t pagesSent = 0;
	float temperatureC = 0.0f;
};

I2cPanel::I2cPanel() = default;

I2cPanel::~I2cPanel() {
	stop();
}

void I2cPanel::start(const I2cSettings & settings, const PanelSettings & panel) {
	stop();
	settings_ = settings;
	knobReversed_.store(panel.knobReverse);
	brightness_.store(panel.brightness);
	flip_.store(panel.flip);
	screenOn_.store(true);
	stopRequested_.store(false);
	running_.store(true);
	thread_ = std::thread([this] { run(); });
}

void I2cPanel::stop() {
	stopRequested_.store(true);
	if (thread_.joinable()) thread_.join();
	running_.store(false);
}

bool I2cPanel::latestMotion(MotionSample & sample) const {
	std::lock_guard<std::mutex> lock(mutex_);
	if (!status_.imuOk) return false;
	sample = motion_;
	return true;
}

PanelInput I2cPanel::takeInput() {
	std::lock_guard<std::mutex> lock(mutex_);
	PanelInput out = input_;
	// Keep the held levels; only the counts and edges are consumed.
	input_.turns = 0;
	input_.push = input_.confirm = input_.back = false;
	return out;
}

void I2cPanel::showFrame(const MonoCanvas & canvas) {
	std::lock_guard<std::mutex> lock(mutex_);
	if (canvas.bytes() == wanted_) return;
	wanted_ = canvas.bytes();
	frameChanged_ = true;
}

void I2cPanel::setScreen(bool on, int brightness, bool flip) {
	screenOn_.store(on);
	brightness_.store(std::clamp(brightness, 0, 4));
	flip_.store(flip);
}

I2cPanel::Status I2cPanel::status() const {
	std::lock_guard<std::mutex> lock(mutex_);
	return status_;
}

// ------------------------------------------------------------------ thread --

void I2cPanel::run() {
	lowerThreadPriority();
	Devices d;
	d.imuEveryTicks = std::max(1, static_cast<int>(1000.0f / std::max(settings_.imuRateHz, 1) / 5.0f + 0.5f));
	if (d.bus.open(settings_.bus)) openMissing(d);
	{
		std::lock_guard<std::mutex> lock(mutex_);
		status_.busOpen = d.bus.isOpen();
	}

	Clock::time_point next = Clock::now();
	while (!stopRequested_.load()) {
		next += kTick;
		if (d.bus.isOpen()) {
			if (d.imuOk && d.tick % static_cast<uint64_t>(d.imuEveryTicks) == 0) tickMotion(d);
			if (d.knobOk && d.tick % kKnobEveryTicks == 1) tickKnob(d);
			if (d.screenOk) tickScreen(d);
			if (d.tick % kRetryEveryTicks == kRetryEveryTicks - 1) openMissing(d);
		}
		if (d.tick % kStatsEveryTicks == 0) {
			std::lock_guard<std::mutex> lock(mutex_);
			status_.displayOk = d.screenOk;
			status_.knobOk = d.knobOk;
			status_.imuOk = d.imuOk;
			status_.knobProduct = d.knobProduct;
			status_.errors = d.errors;
			status_.imuTemperatureC = d.temperatureC;
			status_.imuRateHz = static_cast<float>(d.imuReads);
			status_.pagesPerSecond = static_cast<float>(d.pagesSent);
			d.imuReads = 0;
			d.pagesSent = 0;
		}
		++d.tick;
		// A tick that overran (slow bus) starts the next one at once, without
		// trying to catch up.
		Clock::time_point now = Clock::now();
		if (next > now) std::this_thread::sleep_until(next);
		else next = now;
	}
	if (d.screenOk) d.screen->setPower(false); // a frozen menu would look like a crash
	std::lock_guard<std::mutex> lock(mutex_);
	status_ = Status {};
}

void I2cPanel::openMissing(Devices & d) {
	if (settings_.display && !d.screenOk) {
		d.screen = std::make_unique<Ssd1306>(d.bus, static_cast<uint8_t>(settings_.displayAddress));
		bool flip = flip_.load();
		d.screenOk = d.screen->begin(flip);
		if (d.screenOk) {
			d.shown.fill(0); // begin() blanked it: resend the whole picture
			d.appliedBrightness = -1;
			d.appliedOn = true;
			d.appliedFlip = flip;
		}
	}
	if (settings_.display && !d.knobOk) {
		d.knob = std::make_unique<KnobBoard>(d.bus, static_cast<uint8_t>(settings_.knobAddress));
		d.knobOk = d.knob->begin();
		d.knobProduct = d.knobOk ? d.knob->productCode() : 0;
	}
	if (settings_.motionSensor && !d.imuOk) {
		d.imu = std::make_unique<Lsm6ds3trc>(d.bus, static_cast<uint8_t>(settings_.imuAddress));
		Lsm6ds3trc::Config config;
		config.accelRangeG = settings_.accelRangeG;
		config.gyroRangeDps = settings_.gyroRangeDps;
		config.rateHz = settings_.imuRateHz;
		d.imuOk = d.imu->begin(config);
	}
	std::lock_guard<std::mutex> lock(mutex_);
	status_.displayOk = d.screenOk;
	status_.knobOk = d.knobOk;
	status_.imuOk = d.imuOk;
	status_.knobProduct = d.knobProduct;
}

void I2cPanel::tickMotion(Devices & d) {
	Lsm6ds3trc::Sample s;
	if (!d.imu->read(s)) {
		++d.errors;
		d.imuOk = false;
		std::lock_guard<std::mutex> lock(mutex_);
		status_.imuOk = false;
		return;
	}
	++d.imuReads;
	d.temperatureC = s.temperatureC;
	MotionSample m;
	m.x = s.ax;
	m.y = s.ay;
	m.z = s.az;
	m.valid = true;
	m.gx = s.gx;
	m.gy = s.gy;
	m.gz = s.gz;
	m.gyroValid = true;
	std::lock_guard<std::mutex> lock(mutex_);
	motion_ = m;
}

void I2cPanel::tickKnob(Devices & d) {
	d.knob->setReversed(knobReversed_.load());
	PanelInput in;
	if (!d.knob->poll(in)) {
		++d.errors;
		d.knobOk = false;
		std::lock_guard<std::mutex> lock(mutex_);
		input_.pushDown = input_.confirmDown = input_.backDown = false; // never stuck "held"
		return;
	}
	std::lock_guard<std::mutex> lock(mutex_);
	input_.merge(in);
}

void I2cPanel::tickScreen(Devices & d) {
	bool on = screenOn_.load();
	int brightness = brightness_.load();
	bool ok = true;
	if (on != d.appliedOn) {
		ok = d.screen->setPower(on);
		d.appliedOn = on;
	}
	bool flip = flip_.load();
	if (ok && flip != d.appliedFlip) {
		ok = d.screen->setFlip(flip); // the picture in the screen's memory just turns
		d.appliedFlip = flip;
	}
	if (ok && brightness != d.appliedBrightness) {
		ok = d.screen->setContrast(kContrast[std::clamp(brightness, 0, 4)]);
		d.appliedBrightness = brightness;
	}
	if (ok) {
		std::lock_guard<std::mutex> lock(mutex_);
		if (frameChanged_) {
			d.pending = wanted_;
			frameChanged_ = false;
		}
	}
	// Send the next page that differs, round robin so a busy area cannot
	// starve the rest of the screen.
	for (int i = 0; ok && i < MonoCanvas::kPages; ++i) {
		int page = (d.nextPage + i) % MonoCanvas::kPages;
		const uint8_t * want = d.pending.data() + page * MonoCanvas::kWidth;
		uint8_t * shown = d.shown.data() + page * MonoCanvas::kWidth;
		if (std::memcmp(want, shown, MonoCanvas::kWidth) == 0) continue;
		ok = d.screen->writePage(page, want);
		if (ok) {
			std::memcpy(shown, want, MonoCanvas::kWidth);
			++d.pagesSent;
		}
		d.nextPage = (page + 1) % MonoCanvas::kPages;
		break;
	}
	if (!ok) {
		++d.errors;
		d.screenOk = false;
	}
}

} // namespace gm
