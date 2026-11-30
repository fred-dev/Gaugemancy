#include "PanelMenu.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gm {

namespace {
constexpr int kVisibleRows = 7; // below the title line
constexpr uint64_t kCountdownMs = 3000;
constexpr uint64_t kGyroCountdownMs = 2000;
constexpr uint64_t kDoneShownMs = 3000;

const std::vector<int> kDimChoices = { 0, 10, 30, 60, 120, 300 };
const std::vector<std::string> kDimLabels = { "never", "10 s", "30 s", "1 min", "2 min", "5 min" };
const std::vector<int> kSleepChoices = { 0, 60, 120, 300, 600, 1800 };
const std::vector<std::string> kSleepLabels = { "never", "1 min", "2 min", "5 min", "10 min", "30 min" };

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

std::string presetLine(int index, const std::string & name) {
	return std::to_string(index + 1) + " " + name;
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

std::string PanelMenu::formatDb(float gain) {
	float db = gainToDb(gain);
	if (db < kMinDb) return "off";
	char text[16];
	std::snprintf(text, sizeof(text), "%+.0fdB", std::round(db) == 0.0f ? 0.0f : db);
	return text;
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
		return false;
	}
}

// ============================================================= navigation --

void PanelMenu::go(Screen screen) {
	cursorStack_.push_back({ screen_, cursor_ });
	screen_ = screen;
	cursor_ = 0;
	scroll_ = 0;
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
	scroll_ = 0;
	holdStartMs_ = 0;
	holdUsed_ = true;
	if (screen_ == Screen::Home) goHome();
}

void PanelMenu::goHome() {
	screen_ = Screen::Home;
	cursorStack_.clear();
	cursor_ = 0;
	scroll_ = 0;
	holdStartMs_ = 0;
	holdUsed_ = true;
}

void PanelMenu::save(PanelHost & host) {
	host.saveSettings();
	unsaved_ = false;
	toast("Saving...", nowMs_);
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
			toast("Hold the knob: menu", nowMs);
		}
		break;
	case Screen::Menu:
	case Screen::Presets:
	case Screen::Volume:
	case Screen::Sensors:
	case Screen::Display:
		updateList(input, host);
		break;
	case Screen::Edit:
		updateEdit(input);
		break;
	case Screen::Balls:
	case Screen::Motion:
		if (input.push || input.confirm || input.back) back();
		break;
	case Screen::Status:
		if (input.turns != 0) {
			int lines = static_cast<int>(host.statusLines().size());
			scroll_ = std::clamp(scroll_ + input.turns, 0, std::max(0, lines - kVisibleRows));
		}
		if (input.push || input.confirm || input.back) back();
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
	if (input.turns != 0) toast("Locked: hold the knob", nowMs);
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
	if ((input.push || input.confirm) && list[cursor_].action) {
		list[cursor_].action();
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
	edit_.title = device ? "Device volume" : "Preset volume";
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

std::string PanelMenu::title(PanelHost & host) const {
	switch (screen_) {
	case Screen::Menu: return "Menu";
	case Screen::Presets: return "Presets (" + std::to_string(host.presetCount()) + ")";
	case Screen::Volume: return "Volume";
	case Screen::Sensors: return "Sensors";
	case Screen::Display: return "Display";
	default: return "";
	}
}

std::vector<PanelMenu::Item> PanelMenu::items(PanelHost & host) const {
	PanelMenu * self = const_cast<PanelMenu *>(this); // actions change the menu
	PanelHost * h = &host;
	std::vector<Item> list;
	std::string saveMark = unsaved_ ? "*" : "";

	switch (screen_) {
	case Screen::Menu:
		list.push_back({ "< Home", "", [self] { self->goHome(); } });
		list.push_back({ "Presets", ">", [self, h] {
			self->go(Screen::Presets);
			self->cursor_ = h->currentPreset() + 1; // start on the one playing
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
		list.push_back({ "Speaker on/off", "", [self, h] {
			h->toggleSpeaker();
			self->toast("Speaker switched", self->nowMs_);
		} });
		list.push_back({ "Status", ">", [self] { self->go(Screen::Status); } });
		list.push_back({ "Display", ">", [self] { self->go(Screen::Display); } });
		list.push_back({ "Save settings", saveMark, [self, h] { self->save(*h); } });
		if (host.canShutDown()) {
			list.push_back({ "Shut down", ">", [self] { self->go(Screen::ShutDown); } });
		}
		break;

	case Screen::Presets:
		list.push_back({ "< Back", "", [self] { self->back(); } });
		for (int i = 0; i < host.presetCount(); ++i) {
			std::string mark = i == host.currentPreset() ? "*" : " ";
			std::string value = i == host.queuedPreset() ? "next" : "";
			list.push_back({ mark + presetLine(i, host.presetName(i)), value, [self, h, i] {
				if (i != h->currentPreset() || h->queuedPreset() >= 0) {
					h->choosePreset(i);
					self->toast("Preset " + std::to_string(i + 1), self->nowMs_);
				}
				self->goHome();
			} });
		}
		break;

	case Screen::Volume:
		list.push_back({ "< Back", "", [self] { self->back(); } });
		list.push_back({ "Device", formatDb(host.deviceGain()), [self, h] { self->startVolumeEdit(true, *h); } });
		list.push_back({ "This preset", formatDb(host.presetGain()), [self, h] { self->startVolumeEdit(false, *h); } });
		list.push_back({ "Save settings", saveMark, [self, h] { self->save(*h); } });
		break;

	case Screen::Sensors:
		list.push_back({ "< Back", "", [self] { self->back(); } });
		list.push_back({ "Balls (live)", ">", [self] { self->go(Screen::Balls); } });
		list.push_back({ "Motion (live)", ">", [self] { self->go(Screen::Motion); } });
		list.push_back({ "Recalibrate", ">", [self] {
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
		list.push_back({ "Brightness", std::to_string(p.brightness + 1) + "/5", [self, h] {
			self->startChoiceEdit("Brightness", { "1", "2", "3", "4", "5" }, h->panelSettings().brightness,
				[h](int i) { h->panelSettings().brightness = i; });
		} });
		list.push_back({ "Dim after", kDimLabels[nearestIndex(kDimChoices, p.dimSeconds)], [self, h] {
			self->startChoiceEdit("Dim after", kDimLabels, nearestIndex(kDimChoices, h->panelSettings().dimSeconds),
				[h](int i) { h->panelSettings().dimSeconds = kDimChoices[i]; });
		} });
		list.push_back({ "Sleep after", kSleepLabels[nearestIndex(kSleepChoices, p.sleepSeconds)], [self, h] {
			self->startChoiceEdit("Sleep after", kSleepLabels,
				nearestIndex(kSleepChoices, h->panelSettings().sleepSeconds),
				[h](int i) { h->panelSettings().sleepSeconds = kSleepChoices[i]; });
		} });
		list.push_back({ "Knob", p.knobReverse ? "reversed" : "normal", [self, h] {
			h->panelSettings().knobReverse = !h->panelSettings().knobReverse;
			self->unsaved_ = true;
		} });
		list.push_back({ "Flip screen", onOff(p.flip), [self, h] {
			h->panelSettings().flip = !h->panelSettings().flip;
			self->unsaved_ = true;
		} });
		list.push_back({ "Lock home", onOff(p.lockHome), [self, h] {
			h->panelSettings().lockHome = !h->panelSettings().lockHome;
			self->unsaved_ = true;
		} });
		list.push_back({ "Save settings", saveMark, [self, h] { self->save(*h); } });
		break;
	}

	default:
		break;
	}
	return list;
}

// ================================================================= render --

void PanelMenu::render(MonoCanvas & c, uint64_t nowMs, PanelHost & host) const {
	c.clear();
	switch (screen_) {
	case Screen::Home: renderHome(c, nowMs, host); break;
	case Screen::Menu:
	case Screen::Presets:
	case Screen::Volume:
	case Screen::Sensors:
	case Screen::Display: renderList(c, host); break;
	case Screen::Edit: renderEdit(c); break;
	case Screen::Balls: renderBalls(c, host); break;
	case Screen::Motion: renderMotion(c, host); break;
	case Screen::Calibrate: renderCalibrate(c, nowMs, host); break;
	case Screen::Status: renderStatus(c, host); break;
	case Screen::ShutDown: renderShutDown(c, nowMs); break;
	}
}

void PanelMenu::renderTitle(MonoCanvas & c, const std::string & text) const {
	c.fillRect(0, 0, MonoCanvas::kWidth, MonoCanvas::kLineHeight);
	c.text(1, 0, fitText(text, MonoCanvas::kColumns), false);
}

void PanelMenu::renderFooter(MonoCanvas & c, uint64_t nowMs, const std::string & fallback) const {
	const std::string & text = nowMs < toastUntilMs_ ? toast_ : fallback;
	c.textLine(7, text);
}

void PanelMenu::renderHome(MonoCanvas & c, uint64_t nowMs, PanelHost & host) const {
	int count = host.presetCount();
	int current = host.currentPreset();
	std::string left = "P" + std::to_string(current + 1) + "/" + std::to_string(count);
	std::string right = shortMode(host.modeName());
	c.fillRect(0, 0, MonoCanvas::kWidth, MonoCanvas::kLineHeight);
	c.text(1, 0, left, false);
	c.text(MonoCanvas::kWidth - MonoCanvas::textWidth(right), 0, right, false);

	c.text(0, 9, fitText(host.presetName(current), MonoCanvas::kColumns));
	int queued = host.queuedPreset();
	if (queued >= 0) {
		c.text(0, 18, fitText("next " + presetLine(queued, host.presetName(queued)), MonoCanvas::kColumns));
	} else if (host.presetFading()) {
		c.text(0, 18, "crossfading...");
	}
	c.text(0, 27, "Vol " + formatDb(host.deviceGain()) + "  Pre " + formatDb(host.presetGain()));

	// Six balls as columns, then the output meter, then the tilt dot.
	const ControlInputs & in = host.controlInputs();
	constexpr int top = 37, height = 17;
	for (int i = 0; i < kNumSensors; ++i) {
		int x = 1 + i * 13;
		c.rect(x, top, 10, height);
		int fill = static_cast<int>(std::clamp(in.sensor(i), 0.0f, 1.0f) * (height - 2) + 0.5f);
		c.fillRect(x + 1, top + height - 1 - fill, 8, fill);
	}
	int meter = static_cast<int>(std::clamp(host.outputLevel(), 0.0f, 1.0f) * (height - 2) + 0.5f);
	c.rect(82, top, 6, height);
	c.fillRect(83, top + height - 1 - meter, 4, meter);
	if (in.motionAvailable) {
		c.circle(108, top + 8, 8);
		int dx = static_cast<int>((in.get(ModSource::TiltX) - 0.5f) * 14.0f);
		int dy = static_cast<int>((in.get(ModSource::TiltY) - 0.5f) * 14.0f);
		c.fillCircle(108 + dx, top + 8 + dy, 2);
	}

	bool lock = host.panelSettings().lockHome;
	bool holding = holdStartMs_ != 0 && !holdUsed_;
	if (lock && holding) {
		float held = static_cast<float>(nowMs - holdStartMs_) / static_cast<float>(kHoldToOpenMs);
		c.bar(0, 57, MonoCanvas::kWidth, 7, held);
		return;
	}
	renderFooter(c, nowMs, lock ? "hold knob: menu" : "push: menu");
}

void PanelMenu::renderList(MonoCanvas & c, PanelHost & host) const {
	std::vector<Item> list = items(host);
	renderTitle(c, title(host));
	int count = static_cast<int>(list.size());
	int first = std::clamp(cursor_ - kVisibleRows / 2, 0, std::max(0, count - kVisibleRows));
	for (int row = 0; row < kVisibleRows && first + row < count; ++row) {
		const Item & item = list[first + row];
		int y = (row + 1) * MonoCanvas::kLineHeight;
		int valueColumns = static_cast<int>(item.value.size());
		int labelColumns = MonoCanvas::kColumns - (valueColumns > 0 ? valueColumns + 1 : 0);
		c.text(0, y, fitText(item.label, labelColumns));
		if (valueColumns > 0) c.text(MonoCanvas::kWidth - MonoCanvas::textWidth(item.value) + 1, y, item.value);
		if (first + row == cursor_) c.invertRect(0, y, MonoCanvas::kWidth, MonoCanvas::kLineHeight);
	}
}

void PanelMenu::renderEdit(MonoCanvas & c) const {
	renderTitle(c, edit_.title);
	int count = static_cast<int>(edit_.labels.size());
	std::string value = count > 0 ? edit_.labels[edit_.index] : "";
	int width = MonoCanvas::textWidth(value, 2);
	c.text((MonoCanvas::kWidth - width) / 2, 18, value, true, 2);
	float position = count > 1 ? static_cast<float>(edit_.index) / static_cast<float>(count - 1) : 0.0f;
	c.bar(4, 40, MonoCanvas::kWidth - 8, 7, position);
	c.textLine(7, "push:keep  back:undo");
}

void PanelMenu::renderBalls(MonoCanvas & c, PanelHost & host) const {
	renderTitle(c, "Balls   raw / zero");
	const ControlInputs & in = host.controlInputs();
	RawSensorFrame raw = host.rawSensors();
	RawSensorFrame zero = host.zeroPoints();
	for (int i = 0; i < kNumSensors; ++i) {
		int y = (i + 1) * MonoCanvas::kLineHeight;
		c.text(0, y, std::to_string(i + 1));
		c.bar(8, y, 56, 7, in.sensor(i));
		c.text(68, y, std::to_string(raw[i]) + "/" + std::to_string(zero[i]));
	}
	c.text(0, 56, "T");
	c.bar(8, 56, 56, 7, in.get(ModSource::Total));
}

void PanelMenu::renderMotion(MonoCanvas & c, PanelHost & host) const {
	renderTitle(c, "Motion");
	if (!host.motionPresent()) {
		c.textLine(2, "No motion sensor");
		c.textLine(3, "(I2C off or missing)");
		return;
	}
	const ControlInputs & in = host.controlInputs();
	MotionSample m = host.motionSample();
	// Bubble level.
	c.circle(19, 35, 17);
	c.hline(14, 35, 11);
	c.vline(19, 30, 11);
	int dx = static_cast<int>((in.get(ModSource::TiltX) - 0.5f) * 30.0f);
	int dy = static_cast<int>((in.get(ModSource::TiltY) - 0.5f) * 30.0f);
	c.fillCircle(19 + dx, 35 + dy, 3);

	c.text(42, 9, "shake");
	c.bar(76, 9, 52, 7, in.get(ModSource::Shake));
	c.text(42, 18, "spin");
	c.bar(76, 18, 52, 7, in.get(ModSource::Spin));
	c.text(42, 27, "twist");
	c.rect(76, 27, 52, 7);
	c.vline(101, 27, 7);
	int twist = static_cast<int>((in.get(ModSource::Twist) - 0.5f) * 48.0f);
	c.fillRect(twist < 0 ? 101 + twist : 101, 29, std::abs(twist) + 1, 3);
	// 14 characters fit right of the bubble.
	char line[48];
	std::snprintf(line, sizeof(line), "g%+4.0f%+4.0f%+4.0f", m.gx, m.gy, m.gz);
	c.text(42, 38, fitText(line, 14));
	std::snprintf(line, sizeof(line), "a%+4.1f%+4.1f%+4.1f", m.x, m.y, m.z);
	c.text(42, 47, fitText(line, 14));
	c.textLine(7, in.motionAvailable ? "push: back" : "has gyro is off");
}

void PanelMenu::renderCalibrate(MonoCanvas & c, uint64_t nowMs, PanelHost & host) const {
	renderTitle(c, calibrateGyroOnly_ ? "Zero gyro" : "Recalibrate");
	switch (calibrationPhase_) {
	case CalibrationPhase::Confirm:
		if (calibrateGyroOnly_) {
			c.textLine(2, "Keep it still.");
			c.textLine(3, "(balls may be held)");
		} else {
			c.textLine(2, "Let go of the balls");
			c.textLine(3, "and keep it still.");
		}
		c.textLine(5, "Push: start");
		c.textLine(7, "back: cancel");
		break;
	case CalibrationPhase::Countdown: {
		uint64_t length = calibrateGyroOnly_ ? kGyroCountdownMs : kCountdownMs;
		uint64_t left = length - std::min(length, nowMs - phaseStartMs_);
		std::string digit = std::to_string((left + 999) / 1000);
		c.textLine(1, "Hands off...");
		c.text((MonoCanvas::kWidth - MonoCanvas::textWidth(digit, 3)) / 2, 24, digit, true, 3);
		c.textLine(7, "back: cancel");
		break;
	}
	case CalibrationPhase::Measuring:
		c.textLine(3, "Measuring...");
		break;
	case CalibrationPhase::Done: {
		if (calibrateGyroOnly_) {
			c.textLine(3, "Done.");
			break;
		}
		c.textLine(2, "Done. Ball zeros:");
		RawSensorFrame zero = host.zeroPoints();
		c.textLine(4, std::to_string(zero[0]) + " " + std::to_string(zero[1]) + " " + std::to_string(zero[2]));
		c.textLine(5, std::to_string(zero[3]) + " " + std::to_string(zero[4]) + " " + std::to_string(zero[5]));
		break;
	}
	}
}

void PanelMenu::renderStatus(MonoCanvas & c, PanelHost & host) const {
	renderTitle(c, "Status");
	std::vector<std::string> lines = host.statusLines();
	for (int row = 0; row < kVisibleRows && scroll_ + row < static_cast<int>(lines.size()); ++row) {
		c.textLine(row + 1, lines[scroll_ + row]);
	}
}

void PanelMenu::renderShutDown(MonoCanvas & c, uint64_t nowMs) const {
	renderTitle(c, "Shut down");
	c.textLine(2, "Hold the knob down");
	c.textLine(3, "for 2 seconds.");
	float held = (holdStartMs_ != 0 && !holdUsed_)
		? static_cast<float>(nowMs - holdStartMs_) / static_cast<float>(kHoldToShutDownMs)
		: 0.0f;
	c.bar(4, 38, MonoCanvas::kWidth - 8, 7, held);
	renderFooter(c, nowMs, "turn/back: cancel");
}

} // namespace gm
