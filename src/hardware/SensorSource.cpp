#include "SensorSource.h"

#include "I2cPanel.h"

#define OFXGPIO_NO_LEGACY
#include "ofxGPIO.h"

namespace gm {

namespace {

// ------------------------------------------------------------------ hardware

class HardwareSensorSource : public SensorSource {
public:
	HardwareSensorSource(const HardwareSettings & settings, const I2cPanel * i2c) : settings_(settings), i2c_(i2c) {}

	bool open(std::string & error) override {
		if (!adc_.open(settings_.spiDevice)) {
			error = "ADC: " + adc_.lastError();
			return false;
		}
		return true;
	}

	bool read(uint64_t, float, SensorFrame & frame) override {
		frame.isRaw = true;
		bool ok = true;
		for (int i = 0; i < kNumSensors; ++i) {
			int value = adc_.readChannel(settings_.adcChannels[i]);
			if (value < 0) {
				ok = false;
				value = 0;
			}
			frame.raw[i] = value;
		}
		// The motion sensor is read on the I2C thread; this only copies the
		// latest sample (no bus traffic here).
		frame.motion = MotionSample {};
		motionPresent_ = i2c_ != nullptr && i2c_->latestMotion(frame.motion);
		return ok;
	}

	std::string name() const override { return "hardware"; }
	bool motionPresent() const override { return motionPresent_; }

private:
	HardwareSettings settings_;
	const I2cPanel * i2c_;
	ofxgpio::Mcp3008 adc_;
	bool motionPresent_ = false;
};

// -------------------------------------------------------------------- replay

class ReplaySensorSource : public SensorSource {
public:
	ReplaySensorSource(std::string path, bool loop) : path_(std::move(path)), loop_(loop) {}

	bool open(std::string & error) override {
		started_ = false;
		return playback_.load(path_, error);
	}

	bool read(uint64_t nowMs, float, SensorFrame & frame) override {
		if (!started_) {
			startMs_ = nowMs;
			started_ = true;
		}
		const RecordedFrame & recorded = playback_.frameAt(nowMs - startMs_, loop_);
		frame.isRaw = true;
		frame.raw = recorded.raw;
		frame.motion = recorded.motion;
		return true;
	}

	std::string name() const override { return "replay"; }

private:
	std::string path_;
	bool loop_;
	SensorPlayback playback_;
	bool started_ = false;
	uint64_t startMs_ = 0;
};

// ---------------------------------------------------------------- simulation

class SimulatedSensorSource : public SensorSource {
public:
	explicit SimulatedSensorSource(SensorSimulator & simulator) : simulator_(simulator) {}

	bool open(std::string &) override { return true; }

	bool read(uint64_t, float dtSeconds, SensorFrame & frame) override {
		frame.isRaw = false;
		frame.normalised = simulator_.update(dtSeconds);
		frame.motion = simulator_.motion();
		return true;
	}

	std::string name() const override { return "simulation"; }

private:
	SensorSimulator & simulator_;
};

} // namespace

std::unique_ptr<SensorSource> makeHardwareSensorSource(const HardwareSettings & settings, const I2cPanel * i2c) {
	return std::make_unique<HardwareSensorSource>(settings, i2c);
}

std::unique_ptr<SensorSource> makeReplaySensorSource(const std::string & path, bool loop) {
	return std::make_unique<ReplaySensorSource>(path, loop);
}

std::unique_ptr<SensorSource> makeSimulatedSensorSource(SensorSimulator & simulator) {
	return std::make_unique<SimulatedSensorSource>(simulator);
}

} // namespace gm
