#include "PanelMenu.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gm {

namespace {
constexpr int kBig = MonoCanvas::kBig;
constexpr int kW = MonoCanvas::kWidth;
constexpr int kLine = MonoCanvas::kBigLineHeight;     // 16 px
constexpr int kRows = MonoCanvas::kBigLines - 1;      // 3 rows below the title
constexpr int kTextLeft = 4;                          // room for the "playing" mark
constexpr uint64_t kCountdownMs = 3000;
constexpr uint64_t kGyroCountdownMs = 2000;
constexpr uint64_t kDoneShownMs = 3000;
// Sliding text: wait, slide, wait at the end, start again.
constexpr uint64_t kSlideWaitMs = 1200;
constexpr uint64_t kSlideEndMs = 1000;
constexpr float kSlidePxPerSecond = 36.0f;

const std::vector<int> kDimChoices = { 0, 10, 30, 60, 120, 300 };
const std::vector<std::string> kDimLabels = { "never", "10 s", "30 s", "1 min", "2 min", "5 min" };
const std::vector<std::string> kDimShort = { "never", "10s", "30s", "1m", "2m", "5m" };
const std::vector<int> kSleepChoices = { 0, 60, 120, 300, 600, 1800 };
const std::vector<std::string> kSleepLabels = { "never", "1 min", "2 min", "5 min", "10 min", "30 min" };
const std::vector<std::string> kSleepShort = { "never", "1m", "2m", "5m", "10m", "30m" };

int nearestIndex(const std::vector<int> & choices, int value) {
	int best = 0;
	for (int i = 1; i < static_cast<int>(choices.size()); ++i) {
		if (std::abs(choices[i] - value) < std::abs(choices[best] - value)) best = i;
	}
	return best;
}

std::string onOff(bool value) {
	return value ? "on" : "off";
}

std::string shortMode(const std::string & mode) {
	if (mode == "granular") return "PLAYING";
	if (mode == "wait for narration") return "WAITING";
	if (mode == "play narration") return "NARRATION";
	if (mode == "narration glitch") return "GLITCH";
	return mode;
}

int bigWidth(const std::string & s) {
	return MonoCanvas::textWidth(s, kBig);
}

std::string pair(int a, int b) {
	char text[32];
	std::snprintf(text, sizeof(text), "%4d  %4d", a, b);
	return text;
}
} // namespace

// ================================================================ helpers --

float PanelMenu::gainToDb(float gain) {
	if (gain <= 0.0f) return kMinDb - 1.0f;
	return std::max(20.0f * std::log10(gain), kMinDb - 1.0f);
}

float PanelMenu::dbToGain(float db) {
	if (db < kMinDb) return 0.0f;
	return std::pow(10.0f, db / 20.0f);
}

std::string PanelMenu::formatDbShort(float gain) {
	float db = gainToDb(gain);
	if (db < kMinDb) return "off";
	char text[16];
	std::snprintf(text, sizeof(text), "%+.0f", std::round(db) == 0.0f ? 0.0f : db);
	return text;
}

std::string PanelMenu::formatDb(float gain) {
	std::string db = formatDbShort(gain);
	return db == "off" ? db : db + "dB";
}

std::vector<std::string> PanelMenu::wrap(const std::string & text, int columns, int lines) {
	std::vector<std::string> out;
	std::string rest = text;
	while (!rest.empty() && static_cast<int>(out.size()) < lines) {
		while (!rest.empty() && rest[0] == ' ') rest.erase(0, 1);
		if (rest.empty()) break;
		if (static_cast<int>(rest.size()) <= columns) {
			out.push_back(rest);
			rest.clear();
			break;
		}
		size_t cut = rest.rfind(' ', static_cast<size_t>(columns));
		if (cut == std::string::npos || cut == 0) cut = static_cast<size_t>(columns);
		out.push_back(rest.substr(0, cut));
		rest = rest.substr(cut);
	}
	if (!out.empty()) {
		while (!out.back().empty() && out.back().back() == ' ') out.back().pop_back();
		// Cut short: say so with a '.' at the end.
		while (!rest.empty() && rest[0] == ' ') rest.erase(0, 1);
		if (!rest.empty()) out.back() = fitText(out.back() + "..", columns);
		else out.back() = fitText(out.back(), columns);
	}
	return out;
}

void PanelMenu::toast(const std::string & message, uint64_t nowMs) {
	toast_ = message;
	toastUntilMs_ = nowMs + kToastMs;
}

PanelMenu::ScreenState PanelMenu::screenState(uint64_t nowMs, const PanelSettings & settings) const {
	ScreenState state;
	state.brightness = std::clamp(settings.brightness, 0, 4);
	uint64_t idle = nowMs > lastInputMs_ ? nowMs - lastInputMs_ : 0;
	if (settings.sleepSeconds > 0 && idle >= static_cast<uint64_t>(settings.sleepSeconds) * 1000) {
		state.on = false;
	} else if (settings.dimSeconds > 0 && idle >= static_cast<uint64_t>(settings.dimSeconds) * 1000) {
		state.brightness = 0;
	}
	return state;
}

bool PanelMenu::isLive() const {
	switch (screen_) {
	case Screen::Home:
	case Screen::Balls:
	case Screen::Motion:
	case Screen::Calibrate:
	case Screen::Status:
	case Screen::ShutDown:
		return true;
	default:
		return scrolling_ || nowMs_ < toastUntilMs_;
	}
}

// ============================================================= navigation --

void PanelMenu::go(Screen screen) {
	cursorStack_.push_back({ screen_, cursor_ });
	screen_ = screen;
	cursor_ = 0;
	page_ = 0;
	// A knob still held from the push that got here must not count as a new hold.
	holdStartMs_ = 0;
	holdUsed_ = true;
}

void PanelMenu::back() {
	if (cursorStack_.empty()) {
		goHome();
		return;
	}
	screen_ = cursorStack_.back().first;
	cursor_ = cursorStack_.back().second;
	cursorStack_.pop_back();
	page_ = 0;
	holdStartMs_ = 0;
	holdUsed_ = true;
	if (screen_ == Screen::Home) goHome();
}

void PanelMenu::goHome() {
	screen_ = Screen::Home;
	cursorStack_.clear();
	cursor_ = 0;
	page_ = 0;
	holdStartMs_ = 0;
	holdUsed_ = true;
}

void PanelMenu::save(PanelHost & host) {
	host.saveSettings();
	unsaved_ = false;
	toast("Saving...", nowMs_);
}

void PanelMenu::openFolder(const std::string & folder, PanelHost & host) {
	go(Screen::Folder);
	folder_ = folder;
	// Start on the preset playing, when it is in this folder.
	std::vector<Item> list = items(host);
	for (int k = 0; k < static_cast<int>(list.size()); ++k) {
		if (list[k].mark) cursor_ = k;
	}
}

// ================================================================= update --

void PanelMenu::update(const PanelInput & input, uint64_t nowMs, PanelHost & host) {
	nowMs_ = nowMs;
	if (!started_) {
		started_ = true;
		lastInputMs_ = nowMs;
	}
	bool edge = input.turns != 0 || input.push || input.confirm || input.back;
	bool active = edge || input.pushDown || input.confirmDown || input.backDown;

	// Asleep: the first touch only wakes the screen.
	bool wasAsleep = !screenState(nowMs, host.panelSettings()).on;
	if (active) lastInputMs_ = nowMs;
	if (wasAsleep && active) {
		holdStartMs_ = 0;
		holdUsed_ = true;
		prevPushDown_ = input.pushDown;
		return;
	}

	// Hold timing: only a press that started on this screen counts.
	if (input.push) {
		holdStartMs_ = nowMs;
		holdUsed_ = false;
	}
	bool released = prevPushDown_ && !input.pushDown;
	prevPushDown_ = input.pushDown;

	bool busy = screen_ == Screen::Calibrate && (calibrationPhase_ == CalibrationPhase::Countdown
								  || calibrationPhase_ == CalibrationPhase::Measuring);
	if (screen_ != Screen::Home && !busy && nowMs - lastInputMs_ > kIdleToHomeMs) {
		goHome();
	}

	switch (screen_) {
	case Screen::Home:
		updateHome(input, nowMs, host);
		if (released && holdStartMs_ != 0 && !holdUsed_ && host.panelSettings().lockHome) {
			toast("Hold knob for menu", nowMs);
		}
		break;
	case Screen::Menu:
	case Screen::Presets:
	case Screen::Folder:
	case Screen::Volume:
	case Screen::Sensors:
	case Screen::Display:
	case Screen::Status:
		updateList(input, host);
		break;
	case Screen::Edit:
		updateEdit(input);
		break;
	case Screen::Balls:
	case Screen::Motion:
		updatePages(input, 3);
		break;
	case Screen::Calibrate:
		updateCalibrate(input, nowMs, host);
		break;
	case Screen::ShutDown:
		updateShutDown(input, nowMs, host);
		break;
	}
	if (!input.pushDown) holdStartMs_ = 0;
}

void PanelMenu::updateHome(const PanelInput & input, uint64_t nowMs, PanelHost & host) {
	if (!host.panelSettings().lockHome) {
		if (input.push || input.confirm) go(Screen::Menu);
		return;
	}
	if (input.turns != 0) toast("Locked: hold knob", nowMs);
	if (input.pushDown && holdStartMs_ != 0 && !holdUsed_ && nowMs - holdStartMs_ >= kHoldToOpenMs) {
		go(Screen::Menu);
	}
}

void PanelMenu::updateList(const PanelInput & input, PanelHost & host) {
	std::vector<Item> list = items(host);
	int count = static_cast<int>(list.size());
	if (count == 0) {
		back();
		return;
	}
	cursor_ = std::clamp(cursor_ + input.turns, 0, count - 1);
	if (input.back) {
		back();
		return;
	}
	if (input.push || input.confirm) {
		if (list[cursor_].action) list[cursor_].action();
		else if (screen_ == Screen::Status) back(); // read only: a push leaves
	}
}

void PanelMenu::updateEdit(const PanelInput & input) {
	int count = static_cast<int>(edit_.labels.size());
	if (input.turns != 0 && count > 0) {
		int index = std::clamp(edit_.index + input.turns, 0, count - 1);
		if (index != edit_.index) {
			edit_.index = index;
			if (edit_.apply) edit_.apply(index);
		}
	}
	if (input.back) {
		if (edit_.undo) edit_.undo();
		back();
		return;
	}
	if (input.push || input.confirm) {
		if (edit_.index != edit_.original) unsaved_ = true;
		back();
	}
}

void PanelMenu::updatePages(const PanelInput & input, int pages) {
	page_ = std::clamp(page_ + input.turns, 0, pages - 1);
	if (input.push || input.confirm || input.back) back();
}

void PanelMenu::updateCalibrate(const PanelInput & input, uint64_t nowMs, PanelHost & host) {
	switch (calibrationPhase_) {
	case CalibrationPhase::Confirm:
		if (input.back) {
			back();
		} else if (input.push || input.confirm) {
			calibrationPhase_ = CalibrationPhase::Countdown;
			phaseStartMs_ = nowMs;
		}
		break;
	case CalibrationPhase::Countdown: {
		if (input.back) {
			back();
			break;
		}
		uint64_t length = calibrateGyroOnly_ ? kGyroCountdownMs : kCountdownMs;
		if (nowMs - phaseStartMs_ >= length) {
			if (calibrateGyroOnly_) host.startGyroCalibration();
			else host.startCalibration();
			calibrationPhase_ = CalibrationPhase::Measuring;
			phaseStartMs_ = nowMs;
		}
		break;
	}
	case CalibrationPhase::Measuring: {
		bool running = calibrateGyroOnly_ ? host.calibratingGyro() : host.calibrating();
		if (!running) {
			calibrationPhase_ = CalibrationPhase::Done;
			phaseStartMs_ = nowMs;
		}
		break;
	}
	case CalibrationPhase::Done:
		if (input.push || input.confirm || input.back || nowMs - phaseStartMs_ >= kDoneShownMs) back();
		break;
	}
}

void PanelMenu::updateShutDown(const PanelInput & input, uint64_t nowMs, PanelHost & host) {
	if (input.back || input.turns != 0) {
		back();
		return;
	}
	if (input.pushDown && holdStartMs_ != 0 && !holdUsed_ && nowMs - holdStartMs_ >= kHoldToShutDownMs) {
		holdUsed_ = true;
		toast("Shutting down", nowMs);
		host.shutDown();
	}
}

void PanelMenu::startVolumeEdit(bool device, PanelHost & host) {
	// Steps: "off", then whole dB from kMinDb to kMaxDb.
	std::vector<std::string> labels = { "off" };
	for (int db = static_cast<int>(kMinDb); db <= static_cast<int>(kMaxDb); ++db) {
		labels.push_back(formatDb(dbToGain(static_cast<float>(db))));
	}
	float gain = device ? host.deviceGain() : host.presetGain();
	float db = gainToDb(gain);
	int index = db < kMinDb ? 0 : 1 + static_cast<int>(std::lround(std::clamp(db, kMinDb, kMaxDb) - kMinDb));

	edit_ = Edit {};
	edit_.title = device ? "Device vol" : "Preset vol";
	edit_.labels = labels;
	edit_.index = edit_.original = index;
	PanelHost * h = &host;
	edit_.apply = [h, device](int i) {
		float g = i == 0 ? 0.0f : dbToGain(kMinDb + static_cast<float>(i - 1));
		if (device) h->setDeviceGain(g);
		else h->setPresetGain(g);
	};
	edit_.undo = [h, device, gain] {
		if (device) h->setDeviceGain(gain);
		else h->setPresetGain(gain);
	};
	go(Screen::Edit);
}

void PanelMenu::startChoiceEdit(const std::string & title, const std::vector<std::string> & labels, int index,
	std::function<void(int)> apply) {
	edit_ = Edit {};
	edit_.title = title;
	edit_.labels = labels;
	edit_.index = edit_.original = std::clamp(index, 0, std::max(0, static_cast<int>(labels.size()) - 1));
	edit_.apply = apply;
	int original = edit_.original;
	edit_.undo = [apply, original] {
		if (apply) apply(original);
	};
	go(Screen::Edit);
}

// ================================================================== lists --

std::string PanelMenu::title(PanelHost &) const {
	switch (screen_) {
	case Screen::Menu: return "Menu";
	case Screen::Presets: return "Presets";
	case Screen::Folder: return folder_;
	case Screen::Volume: return "Volume dB";
	case Screen::Sensors: return "Sensors";
	case Screen::Display: return "Display";
	case Screen::Status: return "Status";
	default: return "";
	}
}

std::vector<PanelMenu::Item> PanelMenu::items(PanelHost & host) const {
	PanelMenu * self = const_cast<PanelMenu *>(this); // actions change the menu
	PanelHost * h = &host;
	std::vector<Item> list;
	std::string saveMark = unsaved_ ? "*" : "";

	auto presetItem = [&](int i) {
		Item item { host.presetName(i), i == host.queuedPreset() ? ".." : "", [self, h, i] {
			if (i != h->currentPreset() || h->queuedPreset() >= 0) {
				h->choosePreset(i);
				self->toast(h->presetName(i), self->nowMs_);
			}
			self->goHome();
		} };
		item.mark = i == host.currentPreset();
		return item;
	};

	switch (screen_) {
	case Screen::Menu:
		list.push_back({ "< Home", "", [self] { self->goHome(); } });
		list.push_back({ "Presets", ">", [self, h] {
			self->go(Screen::Presets);
			std::vector<Item> presets = self->items(*h);
			for (int k = 0; k < static_cast<int>(presets.size()); ++k) {
				if (presets[k].mark) self->cursor_ = k; // start on the one playing
			}
		} });
		list.push_back({ "Volume", ">", [self] { self->go(Screen::Volume); } });
		list.push_back({ "Sensors", ">", [self] { self->go(Screen::Sensors); } });
		if (host.narrationActive()) {
			list.push_back({ "Skip narration", "", [self, h] {
				h->skipNarrationNow();
				self->toast("Narration skipped", self->nowMs_);
				self->goHome();
			} });
		}
		list.push_back({ "Speaker", "", [self, h] {
			h->toggleSpeaker();
			self->toast("Speaker switched", self->nowMs_);
		} });
		list.push_back({ "Status", ">", [self] { self->go(Screen::Status); } });
		list.push_back({ "Display", ">", [self] { self->go(Screen::Display); } });
		list.push_back({ "Save", saveMark, [self, h] { self->save(*h); } });
		if (host.canShutDown()) {
			list.push_back({ "Shut down", ">", [self] { self->go(Screen::ShutDown); } });
		}
		break;

	case Screen::Presets: {
		list.push_back({ "< Back", "", [self] { self->back(); } });
		// The main folder's presets first, then one row per folder.
		std::vector<std::string> folders;
		for (int i = 0; i < host.presetCount(); ++i) {
			std::string folder = host.presetFolder(i);
			if (folder.empty()) {
				list.push_back(presetItem(i));
			} else if (std::find(folders.begin(), folders.end(), folder) == folders.end()) {
				folders.push_back(folder);
			}
		}
		std::string playing = host.presetFolder(host.currentPreset());
		for (const std::string & folder : folders) {
			Item item { folder, ">", [self, h, folder] { self->openFolder(folder, *h); } };
			item.mark = folder == playing;
			list.push_back(item);
		}
		break;
	}

	case Screen::Folder:
		list.push_back({ "< Back", "", [self] { self->back(); } });
		for (int i = 0; i < host.presetCount(); ++i) {
			if (host.presetFolder(i) == folder_) list.push_back(presetItem(i));
		}
		break;

	case Screen::Volume:
		list.push_back({ "< Back", "", [self] { self->back(); } });
		list.push_back({ "Device", formatDbShort(host.deviceGain()), [self, h] { self->startVolumeEdit(true, *h); } });
		list.push_back({ "Preset", formatDbShort(host.presetGain()), [self, h] { self->startVolumeEdit(false, *h); } });
		list.push_back({ "Save", saveMark, [self, h] { self->save(*h); } });
		break;

	case Screen::Sensors:
		list.push_back({ "< Back", "", [self] { self->back(); } });
		list.push_back({ "Balls", ">", [self] { self->go(Screen::Balls); } });
		list.push_back({ "Motion", ">", [self] { self->go(Screen::Motion); } });
		list.push_back({ "Calibrate", ">", [self] {
			self->calibrateGyroOnly_ = false;
			self->calibrationPhase_ = CalibrationPhase::Confirm;
			self->go(Screen::Calibrate);
		} });
		if (host.motionPresent()) {
			list.push_back({ "Zero gyro", ">", [self] {
				self->calibrateGyroOnly_ = true;
				self->calibrationPhase_ = CalibrationPhase::Confirm;
				self->go(Screen::Calibrate);
			} });
		}
		break;

	case Screen::Display: {
		PanelSettings & p = host.panelSettings();
		list.push_back({ "< Back", "", [self] { self->back(); } });
		list.push_back({ "Bright", std::to_string(p.brightness + 1) + "/5", [self, h] {
			self->startChoiceEdit("Brightness", { "1", "2", "3", "4", "5" }, h->panelSettings().brightness,
				[h](int i) { h->panelSettings().brightness = i; });
		} });
		list.push_back({ "Dim", kDimShort[nearestIndex(kDimChoices, p.dimSeconds)], [self, h] {
			self->startChoiceEdit("Dim after", kDimLabels, nearestIndex(kDimChoices, h->panelSettings().dimSeconds),
				[h](int i) { h->panelSettings().dimSeconds = kDimChoices[i]; });
		} });
		list.push_back({ "Sleep", kSleepShort[nearestIndex(kSleepChoices, p.sleepSeconds)], [self, h] {
			self->startChoiceEdit("Sleep after", kSleepLabels,
				nearestIndex(kSleepChoices, h->panelSettings().sleepSeconds),
				[h](int i) { h->panelSettings().sleepSeconds = kSleepChoices[i]; });
		} });
		list.push_back({ "Knob", p.knobReverse ? "rev" : "norm", [self, h] {
			h->panelSettings().knobReverse = !h->panelSettings().knobReverse;
			self->unsaved_ = true;
		} });
		list.push_back({ "Flip", onOff(p.flip), [self, h] {
			h->panelSettings().flip = !h->panelSettings().flip;
			self->unsaved_ = true;
		} });
		list.push_back({ "Lock", onOff(p.lockHome), [self, h] {
			h->panelSettings().lockHome = !h->panelSettings().lockHome;
			self->unsaved_ = true;
		} });
		list.push_back({ "Save", saveMark, [self, h] { self->save(*h); } });
		break;
	}

	case Screen::Status:
		for (const std::string & line : host.statusLines()) list.push_back({ line, "", nullptr });
		break;

	default:
		break;
	}
	return list;
}

// ================================================================= render --

void PanelMenu::bigText(MonoCanvas & c, int x, int y, int w, const std::string & text, bool on, bool scroll,
	uint64_t nowMs) const {
	int width = bigWidth(text);
	if (width <= w + kBig) { // the last column's gap may stick out
		c.text(x, y, text, on, kBig);
		return;
	}
	if (!scroll) {
		c.text(x, y, fitText(text, std::max(1, (w + kBig) / MonoCanvas::kBigCharWidth)), on, kBig);
		return;
	}
	scrolling_ = true;
	const int overflow = width - w;
	const uint64_t slideMs = static_cast<uint64_t>(static_cast<float>(overflow) * 1000.0f / kSlidePxPerSecond);
	const uint64_t t = (nowMs - std::min(nowMs, lastInputMs_)) % (kSlideWaitMs + slideMs + kSlideEndMs);
	int offset = 0;
	if (t >= kSlideWaitMs + slideMs) offset = overflow;
	else if (t > kSlideWaitMs) offset = static_cast<int>(static_cast<float>(t - kSlideWaitMs) * kSlidePxPerSecond / 1000.0f);
	c.setClip(x, y, w, kLine);
	c.text(x - offset, y, text, on, kBig);
	c.clearClip();
}

void PanelMenu::bigLine(MonoCanvas & c, int line, const std::string & text, uint64_t nowMs, bool scroll) const {
	bigText(c, 0, line * kLine + 1, kW, text, true, scroll, nowMs);
}

void PanelMenu::title(MonoCanvas & c, const std::string & text, uint64_t nowMs, const std::string & right) const {
	c.fillRect(0, 0, kW, kLine);
	int rightWidth = right.empty() ? 0 : bigWidth(right);
	// The title comes first: a counter that would push it out is left off.
	if (rightWidth > 0 && bigWidth(text) + rightWidth + 4 > kW - 2 + kBig) rightWidth = 0;
	if (rightWidth > 0) c.text(kW - rightWidth + kBig, 1, right, false, kBig);
	bigText(c, 2, 1, kW - 2 - (rightWidth > 0 ? rightWidth + 4 : 2), text, false, true, nowMs);
}

void PanelMenu::render(MonoCanvas & c, uint64_t nowMs, PanelHost & host) const {
	c.clear();
	scrolling_ = false;
	switch (screen_) {
	case Screen::Home: renderHome(c, nowMs, host); break;
	case Screen::Menu:
	case Screen::Presets:
	case Screen::Folder:
	case Screen::Volume:
	case Screen::Sensors:
	case Screen::Display:
	case Screen::Status: renderList(c, nowMs, host); break;
	case Screen::Edit: renderEdit(c, nowMs); break;
	case Screen::Balls: renderBalls(c, host); break;
	case Screen::Motion: renderMotion(c, host); break;
	case Screen::Calibrate: renderCalibrate(c, nowMs, host); break;
	case Screen::ShutDown: renderShutDown(c, nowMs); break;
	}
	renderToast(c, nowMs);
}

void PanelMenu::renderToast(MonoCanvas & c, uint64_t nowMs) const {
	if (nowMs >= toastUntilMs_ || toast_.empty()) return;
	// Over the bottom half: two lines of the big font.
	std::vector<std::string> lines = wrap(toast_, MonoCanvas::kBigColumns, 2);
	c.fillRect(0, 31, kW, MonoCanvas::kHeight - 31, false);
	c.hline(0, 31, kW);
	for (size_t i = 0; i < lines.size(); ++i) {
		int y = lines.size() == 1 ? 40 : 33 + static_cast<int>(i) * kLine;
		c.text((kW - bigWidth(lines[i]) + kBig) / 2, y, lines[i], true, kBig);
	}
}

void PanelMenu::renderHome(MonoCanvas & c, uint64_t nowMs, PanelHost & host) const {
	int current = host.currentPreset();
	std::string folder = host.presetFolder(current);

	// Line 1: the preset's name (slides when it is long).
	bigText(c, 0, 0, kW, host.presetName(current), true, true, nowMs);

	// Line 2: place in its folder and the device volume - or the narration.
	std::string mode = host.modeName();
	if (mode != "granular") {
		c.text(0, 17, shortMode(mode), true, kBig);
	} else {
		std::string left;
		if (host.queuedPreset() >= 0 || host.presetFading()) {
			left = "fading";
		} else {
			int place = 0, total = 0;
			for (int i = 0; i < host.presetCount(); ++i) {
				if (host.presetFolder(i) != folder) continue;
				++total;
				if (i < current) ++place;
			}
			left = std::to_string(place + 1) + "/" + std::to_string(total);
		}
		std::string right = formatDb(host.deviceGain());
		c.text(0, 17, left, true, kBig);
		c.text(kW - bigWidth(right) + kBig, 17, right, true, kBig);
	}

	// Lower half: the six balls, the output meter and the tilt.
	const ControlInputs & in = host.controlInputs();
	constexpr int top = 34, height = 30;
	for (int i = 0; i < kNumSensors; ++i) {
		int x = i * 14;
		c.rect(x, top, 12, height);
		int fill = static_cast<int>(std::clamp(in.sensor(i), 0.0f, 1.0f) * (height - 2) + 0.5f);
		c.fillRect(x + 1, top + height - 1 - fill, 10, fill);
	}
	int meter = static_cast<int>(std::clamp(host.outputLevel(), 0.0f, 1.0f) * (height - 2) + 0.5f);
	c.rect(86, top, 8, height);
	c.fillRect(87, top + height - 1 - meter, 6, meter);
	if (in.motionAvailable) {
		c.circle(113, top + 15, 14);
		int dx = static_cast<int>((in.get(ModSource::TiltX) - 0.5f) * 22.0f);
		int dy = static_cast<int>((in.get(ModSource::TiltY) - 0.5f) * 22.0f);
		c.fillCircle(113 + dx, top + 15 + dy, 3);
	}

	// Holding the knob to open the menu: a bar fills up instead.
	bool holding = holdStartMs_ != 0 && !holdUsed_;
	if (host.panelSettings().lockHome && holding) {
		float held = static_cast<float>(nowMs - holdStartMs_) / static_cast<float>(kHoldToOpenMs);
		c.fillRect(0, top - 2, kW, MonoCanvas::kHeight - top + 2, false);
		c.text(0, top + 8, "Menu", true, kBig);
		c.bar(52, top + 8, kW - 52, 14, held);
	}
}

void PanelMenu::renderList(MonoCanvas & c, uint64_t nowMs, PanelHost & host) const {
	std::vector<Item> list = items(host);
	int count = static_cast<int>(list.size());
	title(c, title(host), nowMs, count > kRows && screen_ == Screen::Status
			? std::to_string(cursor_ + 1) + "/" + std::to_string(count) : "");
	int first = std::clamp(cursor_ - 1, 0, std::max(0, count - kRows));
	for (int row = 0; row < kRows && first + row < count; ++row) {
		const Item & item = list[first + row];
		bool selected = first + row == cursor_;
		int y = (row + 1) * kLine;
		int valueWidth = item.value.empty() ? 0 : bigWidth(item.value);
		int labelWidth = kW - kTextLeft - (valueWidth > 0 ? valueWidth + 4 : 0);
		if (item.mark) c.fillRect(0, y + 2, 2, kLine - 4);
		bigText(c, kTextLeft, y + 1, labelWidth, item.label, true, selected, nowMs);
		if (valueWidth > 0) c.text(kW - valueWidth + kBig, y + 1, item.value, true, kBig);
		if (selected) c.invertRect(0, y, kW, kLine);
	}
}

void PanelMenu::renderEdit(MonoCanvas & c, uint64_t nowMs) const {
	title(c, edit_.title, nowMs);
	int count = static_cast<int>(edit_.labels.size());
	std::string value = count > 0 ? edit_.labels[edit_.index] : "";
	int scale = MonoCanvas::textWidth(value, 3) <= kW ? 3 : kBig;
	c.text((kW - MonoCanvas::textWidth(value, scale) + scale) / 2, scale == 3 ? 21 : 24, value, true, scale);
	float position = count > 1 ? static_cast<float>(edit_.index) / static_cast<float>(count - 1) : 0.0f;
	c.bar(2, 50, kW - 4, 12, position);
}

void PanelMenu::renderBalls(MonoCanvas & c, PanelHost & host) const {
	const ControlInputs & in = host.controlInputs();
	if (page_ == 0) {
		title(c, "Balls", nowMs_, "1/3");
		constexpr int top = 18, height = 46;
		for (int i = 0; i < kNumSensors; ++i) {
			int x = i * 17;
			c.rect(x, top, 14, height);
			int fill = static_cast<int>(std::clamp(in.sensor(i), 0.0f, 1.0f) * (height - 2) + 0.5f);
			c.fillRect(x + 1, top + height - 1 - fill, 12, fill);
		}
		int total = static_cast<int>(std::clamp(in.get(ModSource::Total), 0.0f, 1.0f) * (height - 2) + 0.5f);
		c.rect(106, top, 22, height);
		c.fillRect(107, top + height - 1 - total, 20, total);
		return;
	}
	RawSensorFrame values = page_ == 1 ? host.rawSensors() : host.zeroPoints();
	title(c, page_ == 1 ? "Raw" : "Zero", nowMs_, page_ == 1 ? "2/3" : "3/3");
	for (int row = 0; row < 3; ++row) bigLine(c, row + 1, pair(values[row * 2], values[row * 2 + 1]), nowMs_, false);
}

void PanelMenu::renderMotion(MonoCanvas & c, PanelHost & host) const {
	if (!host.motionPresent()) {
		title(c, "Motion", nowMs_);
		bigLine(c, 1, "No motion", nowMs_, false);
		bigLine(c, 2, "sensor", nowMs_, false);
		return;
	}
	const ControlInputs & in = host.controlInputs();
	MotionSample m = host.motionSample();
	char line[32];
	if (page_ == 1) {
		title(c, "Gyro", nowMs_, "2/3");
		const float g[3] = { m.gx, m.gy, m.gz };
		for (int i = 0; i < 3; ++i) {
			std::snprintf(line, sizeof(line), "%c %7.0f", "XYZ"[i], g[i]);
			bigLine(c, i + 1, line, nowMs_, false);
		}
		return;
	}
	if (page_ == 2) {
		title(c, "Accel", nowMs_, "3/3");
		const float a[3] = { m.x, m.y, m.z };
		for (int i = 0; i < 3; ++i) {
			std::snprintf(line, sizeof(line), "%c %7.2f", "XYZ"[i], a[i]);
			bigLine(c, i + 1, line, nowMs_, false);
		}
		return;
	}
	title(c, "Motion", nowMs_, in.motionAvailable ? "1/3" : "off"); // off: "has gyro" is off
	// Bubble level on the left, shake / spin / twist on the right.
	constexpr int cx = 23, cy = 41, r = 22;
	c.circle(cx, cy, r);
	c.hline(cx - 5, cy, 11);
	c.vline(cx, cy - 5, 11);
	int dx = static_cast<int>((in.get(ModSource::TiltX) - 0.5f) * 36.0f);
	int dy = static_cast<int>((in.get(ModSource::TiltY) - 0.5f) * 36.0f);
	c.fillCircle(cx + dx, cy + dy, 3);
	const char * labels[3] = { "Sh", "Sp", "Tw" };
	for (int i = 0; i < 3; ++i) {
		int y = 18 + i * 16;
		c.text(50, y, labels[i], true, kBig);
		if (i < 2) {
			c.bar(76, y + 1, 52, 12, in.get(i == 0 ? ModSource::Shake : ModSource::Spin));
		} else {
			c.rect(76, y + 1, 52, 12);
			c.vline(101, y + 1, 12);
			int twist = static_cast<int>((in.get(ModSource::Twist) - 0.5f) * 48.0f);
			c.fillRect(twist < 0 ? 101 + twist : 101, y + 3, std::abs(twist) + 1, 8);
		}
	}
}

void PanelMenu::renderCalibrate(MonoCanvas & c, uint64_t nowMs, PanelHost & host) const {
	switch (calibrationPhase_) {
	case CalibrationPhase::Confirm:
		title(c, calibrateGyroOnly_ ? "Zero gyro" : "Calibrate", nowMs);
		if (calibrateGyroOnly_) {
			bigLine(c, 1, "Keep it", nowMs);
			bigLine(c, 2, "still.", nowMs);
		} else {
			bigLine(c, 1, "Hands off,", nowMs);
			bigLine(c, 2, "keep still", nowMs);
		}
		bigLine(c, 3, "Push: go", nowMs);
		break;
	case CalibrationPhase::Countdown: {
		title(c, "Hands off", nowMs);
		uint64_t length = calibrateGyroOnly_ ? kGyroCountdownMs : kCountdownMs;
		uint64_t left = length - std::min(length, nowMs - phaseStartMs_);
		std::string digit = std::to_string((left + 999) / 1000);
		c.text((kW - MonoCanvas::textWidth(digit, 5) + 5) / 2, 24, digit, true, 5);
		break;
	}
	case CalibrationPhase::Measuring:
		title(c, calibrateGyroOnly_ ? "Zero gyro" : "Calibrate", nowMs);
		bigLine(c, 2, "Measuring", nowMs);
		break;
	case CalibrationPhase::Done: {
		if (calibrateGyroOnly_) {
			title(c, "Zero gyro", nowMs);
			bigLine(c, 2, "Done", nowMs);
			break;
		}
		title(c, "Done: zero", nowMs);
		RawSensorFrame zero = host.zeroPoints();
		for (int row = 0; row < 3; ++row) bigLine(c, row + 1, pair(zero[row * 2], zero[row * 2 + 1]), nowMs, false);
		break;
	}
	}
}

void PanelMenu::renderShutDown(MonoCanvas & c, uint64_t nowMs) const {
	title(c, "Shut down", nowMs);
	bigLine(c, 1, "Hold knob", nowMs);
	bigLine(c, 2, "for 2 s", nowMs);
	float held = (holdStartMs_ != 0 && !holdUsed_)
		? static_cast<float>(nowMs - holdStartMs_) / static_cast<float>(kHoldToShutDownMs)
		: 0.0f;
	c.bar(2, 50, kW - 4, 12, held);
}

} // namespace gm
