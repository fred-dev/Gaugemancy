#include "PanelController.h"

#include "Instrument.h"
#include "SystemInfo.h"

#include "../hardware/I2cPanel.h"

#include <algorithm>
#include <cstdio>
#include <fstream>

namespace gm {

namespace {
constexpr uint64_t kLiveFrameMs = 66;    // ~15 fps on live screens
constexpr uint64_t kStillFrameMs = 500;  // other screens: after input, else twice a second
constexpr uint64_t kStatusEveryMs = 1000;

std::string okOrMissing(bool ok) {
	return ok ? "ok" : "MISSING";
}
} // namespace

void PanelController::inject(const PanelInput & input) {
	injected_.merge(input);
}

void PanelController::toast(const std::string & message) {
	menu_.toast(message, nowMs_);
	renderNow_ = true;
}

bool PanelController::shown() const {
	return previewVisible_ || snapshotWanted_ || (i2c_ != nullptr && i2c_->status().displayOk);
}

void PanelController::update(uint64_t nowMs) {
	nowMs_ = nowMs;
	PanelInput hardware = i2c_ != nullptr ? i2c_->takeInput() : PanelInput {};
	PanelInput input = hardware;
	input.merge(injected_);
	// Held: either source (merge() alone would keep only the injected levels).
	input.pushDown = hardware.pushDown || injected_.pushDown || nowMs < heldUntilMs_;
	input.confirmDown = hardware.confirmDown || injected_.confirmDown;
	input.backDown = hardware.backDown || injected_.backDown;
	injected_ = PanelInput {};

	menu_.update(input, nowMs, *this);
	if (input.any()) renderNow_ = true;
	if (menu_.screen() == PanelMenu::Screen::Status) refreshStatus(nowMs);

	PanelMenu::ScreenState screen = menu_.screenState(nowMs, panelSettings());
	if (i2c_ != nullptr) {
		const PanelSettings & settings = panelSettings();
		i2c_->setScreen(screen.on, screen.brightness, settings.flip);
		i2c_->setKnobReversed(settings.knobReverse);
	}
	if (!shown()) return;
	uint64_t interval = menu_.isLive() ? kLiveFrameMs : kStillFrameMs;
	if (!renderNow_ && nowMs - lastRenderMs_ < interval) return;
	renderNow_ = false;
	lastRenderMs_ = nowMs;
	menu_.render(canvas_, nowMs, *this);
	if (i2c_ != nullptr && screen.on) i2c_->showFrame(canvas_);
}

bool PanelController::snapshot(const std::string & path, std::string & error) {
	snapshotWanted_ = true;
	menu_.render(canvas_, nowMs_, *this);
	snapshotWanted_ = false;
	std::ofstream out(path, std::ios::trunc);
	if (!out) {
		error = "cannot write " + path;
		return false;
	}
	out << canvas_.toPbm();
	return true;
}

void PanelController::refreshStatus(uint64_t nowMs) {
	if (!status_.empty() && nowMs - statusMs_ < kStatusEveryMs) return;
	statusMs_ = nowMs;
	SystemInfo info = SystemInfo::read();
	std::vector<std::string> lines;
	char text[64];
	lines.push_back("Host " + info.hostname);
	lines.push_back("IP " + (info.ipAddress.empty() ? std::string("none") : info.ipAddress));
	if (info.cpuTemperatureC >= 0.0f) {
		std::snprintf(text, sizeof(text), "CPU %.0fC load %.2f", info.cpuTemperatureC, info.loadAverage);
		lines.push_back(text);
	}
	if (info.throttledKnown) {
		lines.push_back(info.underVoltageNow ? "POWER: UNDER-VOLTAGE"
				: info.underVoltageSinceBoot ? "Power: low since boot"
											 : "Power ok");
	}
	std::string audio = !instrument_.audioOpen() ? "off" : instrument_.audioStalled() ? "STALLED" : "running";
	lines.push_back("Audio " + audio);
	lines.push_back("Dropped buffers " + std::to_string(instrument_.audio().skippedCallbacks()));
	lines.push_back("Profile " + instrument_.profile().name);
	lines.push_back("Sensors " + instrument_.sensorSourceName());
	const I2cSettings & i2c = instrument_.profile().hardware.i2c;
	if (!i2c.enabled) {
		lines.push_back("I2C off (profile)");
	} else if (i2c_ == nullptr) {
		lines.push_back("I2C: no bus here");
	} else {
		I2cPanel::Status s = i2c_->status();
		lines.push_back("Screen " + okOrMissing(s.displayOk));
		std::string knob = "Knob " + okOrMissing(s.knobOk);
		if (s.knobOk && s.knobProduct != 7870) knob += " fw " + std::to_string(s.knobProduct) + "?";
		lines.push_back(knob);
		if (i2c.motionSensor) {
			std::snprintf(text, sizeof(text), "Motion %s %.0fHz %.0fC", s.imuOk ? "ok" : "MISSING", s.imuRateHz,
				s.imuTemperatureC);
			lines.push_back(text);
		}
		lines.push_back("I2C errors " + std::to_string(s.errors));
	}
	if (info.uptimeSeconds >= 0) {
		long m = info.uptimeSeconds / 60;
		std::snprintf(text, sizeof(text), "Up %ldh %02ldm", m / 60, m % 60);
		lines.push_back(text);
	}
	status_ = lines;
}

// ============================================================== PanelHost --

int PanelController::presetCount() const {
	return static_cast<int>(instrument_.presets().size());
}

std::string PanelController::presetName(int index) const {
	const auto & presets = instrument_.presets();
	if (index < 0 || index >= static_cast<int>(presets.size())) return "";
	return presets[index].name;
}

int PanelController::currentPreset() const {
	return instrument_.presetIndex();
}

int PanelController::queuedPreset() const {
	return instrument_.queuedPreset();
}

bool PanelController::presetFading() const {
	return instrument_.audio().isFading();
}

void PanelController::choosePreset(int index) {
	instrument_.selectPreset(index);
}

float PanelController::deviceGain() const {
	return instrument_.profile().audio.masterGain;
}

void PanelController::setDeviceGain(float gain) {
	instrument_.profile().audio.masterGain = std::clamp(gain, 0.0f, 4.0f);
}

float PanelController::presetGain() const {
	return instrument_.preset().masterGain;
}

void PanelController::setPresetGain(float gain) {
	instrument_.preset().masterGain = std::clamp(gain, 0.0f, 4.0f);
}

float PanelController::outputLevel() const {
	return std::max(instrument_.audio().masterMeter(0), instrument_.audio().masterMeter(1));
}

const ControlInputs & PanelController::controlInputs() const {
	return instrument_.inputs();
}

RawSensorFrame PanelController::rawSensors() const {
	return instrument_.lastRaw();
}

RawSensorFrame PanelController::zeroPoints() const {
	return instrument_.zeroPoints();
}

MotionSample PanelController::motionSample() const {
	return instrument_.lastMotion();
}

bool PanelController::motionPresent() const {
	return instrument_.motionPresent();
}

void PanelController::startCalibration() {
	instrument_.recalibrate();
}

bool PanelController::calibrating() const {
	return instrument_.calibrating();
}

void PanelController::startGyroCalibration() {
	instrument_.zeroGyro();
}

bool PanelController::calibratingGyro() const {
	return instrument_.calibratingGyro();
}

std::string PanelController::modeName() const {
	return gm::modeName(instrument_.mode());
}

bool PanelController::narrationActive() const {
	return instrument_.mode() != Mode::Granular;
}

void PanelController::skipNarrationNow() {
	instrument_.playSlotsNow();
}

void PanelController::toggleSpeaker() {
	instrument_.toggleSpeaker();
}

PanelSettings & PanelController::panelSettings() {
	return instrument_.profile().hardware.panel;
}

void PanelController::saveSettings() {
	instrument_.saveInBackground();
}

std::vector<std::string> PanelController::statusLines() const {
	return status_;
}

bool PanelController::canShutDown() const {
	return Instrument::hardwareExpected();
}

void PanelController::shutDown() {
	instrument_.requestShutdown();
}

} // namespace gm
