// Unit tests for the openFrameworks-free core of Gaugemancy.
// Build and run: make -C tests

#include "TestFramework.h"

#include "core/AudioRates.h"
#include "core/BackgroundJobs.h"
#include "core/MonoCanvas.h"
#include "core/PanelMenu.h"
#include "core/ButtonClickDetector.h"
#include "core/Crossfade.h"
#include "core/Curve.h"
#include "core/HitGestureDetector.h"
#include "core/IdleDetector.h"
#include "core/LedPattern.h"
#include "core/MotionProcessor.h"
#include "core/Smoother.h"
#include "core/Options.h"
#include "core/ModeController.h"
#include "core/Playhead.h"
#include "core/SensorProcessor.h"
#include "core/SensorRecording.h"
#include "core/SensorSimulator.h"
#include "core/SettingsJson.h"
#include "core/SettingsStore.h"

#include <filesystem>
#include <fstream>

using namespace gm;

// ======================================================================= curves

TEST(curves_map_0_to_0_and_1_to_1) {
	for (int i = 0; i < static_cast<int>(Curve::Count); ++i) {
		Curve c = static_cast<Curve>(i);
		CHECK_NEAR(applyCurve(c, 0.0f), 0.0f, 1e-6);
		CHECK_NEAR(applyCurve(c, 1.0f), 1.0f, 1e-6);
	}
}

TEST(curves_have_expected_shape) {
	CHECK_NEAR(applyCurve(Curve::Linear, 0.25f), 0.25f, 1e-6);
	CHECK_NEAR(applyCurve(Curve::SquareRoot, 0.25f), 0.5f, 1e-6);
	CHECK_NEAR(applyCurve(Curve::Quartic, 0.5f), 0.0625f, 1e-6);
	CHECK(applyCurve(Curve::Exponential, 0.5f) < 0.05f);
}

TEST(curves_clamp_input) {
	CHECK_NEAR(applyCurve(Curve::Linear, -1.0f), 0.0f, 1e-6);
	CHECK_NEAR(applyCurve(Curve::SquareRoot, 2.0f), 1.0f, 1e-6);
}

TEST(curve_ids_round_trip) {
	for (int i = 0; i < static_cast<int>(Curve::Count); ++i) {
		Curve c = static_cast<Curve>(i);
		CHECK(curveFromId(curveId(c)) == c);
	}
	CHECK(curveFromId("nonsense") == Curve::Linear);
}

// ============================================================ modulated params

TEST(fixed_param_ignores_inputs) {
	ModulatedParam p;
	p.value = 0.3f;
	ControlInputs in;
	in.setSensor(0, 1.0f);
	CHECK_NEAR(p.resolve(in), 0.3f, 1e-6);
}

TEST(modulated_param_interpolates_min_to_max) {
	ModulatedParam p;
	p.min = 100.0f;
	p.max = 300.0f;
	p.source = ModSource::Sensor3;
	ControlInputs in;
	in.setSensor(2, 0.5f);
	CHECK_NEAR(p.resolve(in), 200.0f, 1e-4);
}

TEST(modulated_param_can_be_inverted) {
	ModulatedParam p;
	p.min = 1.0f;
	p.max = 0.0f;
	p.source = ModSource::Total;
	ControlInputs in;
	in.set(ModSource::Total, 0.25f);
	CHECK_NEAR(p.resolve(in), 0.75f, 1e-6);
}

TEST(mod_source_ids_round_trip_and_legacy_indices) {
	for (int i = 0; i < kNumModSources; ++i) {
		ModSource s = static_cast<ModSource>(i);
		CHECK(modSourceFromId(modSourceId(s)) == s);
	}
	CHECK(modSourceFromLegacyIndex(0) == ModSource::None);
	CHECK(modSourceFromLegacyIndex(1) == ModSource::Sensor1);
	CHECK(modSourceFromLegacyIndex(6) == ModSource::Sensor6);
	CHECK(modSourceFromLegacyIndex(7) == ModSource::None);
}

// ============================================================ sensor pipeline

TEST(sensor_normalise_maps_zero_to_max) {
	CHECK_NEAR(SensorProcessor::normalise(200, 200, 600), 0.0f, 1e-6);
	CHECK_NEAR(SensorProcessor::normalise(400, 200, 600), 0.5f, 1e-6);
	CHECK_NEAR(SensorProcessor::normalise(900, 200, 600), 1.0f, 1e-6);
	CHECK_NEAR(SensorProcessor::normalise(100, 200, 600), 0.0f, 1e-6);
	CHECK_NEAR(SensorProcessor::normalise(700, 700, 600), 0.0f, 1e-6); // zero above max
}

TEST(sensor_threshold_silences_noise) {
	CHECK_NEAR(SensorProcessor::shape(0.02f, 0.035f, Curve::Linear), 0.0f, 1e-6);
	CHECK_NEAR(SensorProcessor::shape(0.5f, 0.035f, Curve::Linear), 0.5f, 1e-6);
}

TEST(sensor_calibration_averages_first_frames) {
	SensorSettings settings;
	settings.calibrationFrames = 4;
	settings.maxRaw = 600;
	settings.activeThreshold = 0.0f;
	SensorProcessor proc;
	proc.configure(settings, MotionSettings {});
	proc.beginCalibration();
	RawSensorFrame rest { 200, 210, 190, 200, 200, 200 };
	RawSensorFrame rest2 { 204, 214, 194, 200, 200, 200 };
	for (int i = 0; i < 2; ++i) proc.process(rest, {}, 0.01f);
	for (int i = 0; i < 2; ++i) proc.process(rest2, {}, 0.01f);
	CHECK(!proc.isCalibrating());
	CHECK(proc.zeroPoints()[0] == 202);
	CHECK(proc.zeroPoints()[1] == 212);

	RawSensorFrame squeezed { 401, 212, 192, 200, 200, 200 };
	ControlInputs in = proc.process(squeezed, {}, 0.01f);
	CHECK_NEAR(in.sensor(0), (401.0f - 202.0f) / (600.0f - 202.0f), 1e-5);
	CHECK_NEAR(in.sensor(1), 0.0f, 1e-6);
}

TEST(sensor_outputs_zero_while_calibrating) {
	SensorProcessor proc;
	SensorSettings settings;
	settings.calibrationFrames = 3;
	proc.configure(settings, MotionSettings {});
	proc.beginCalibration();
	ControlInputs in = proc.process({ 1000, 1000, 1000, 1000, 1000, 1000 }, {}, 0.01f);
	CHECK(!in.anySensorActive());
}

TEST(total_pressure_uses_denominator_and_clamps) {
	ControlInputs in;
	in.setSensor(0, 0.5f);
	in.setSensor(1, 1.0f);
	CHECK_NEAR(SensorProcessor::totalPressure(in, 3.0f), 0.5f, 1e-6);
	CHECK_NEAR(SensorProcessor::totalPressure(in, 1.0f), 1.0f, 1e-6);
}

TEST(no_accelerometer_reads_level) {
	SensorProcessor proc;
	proc.setZeroPoints({});
	ControlInputs in = proc.processNormalised({}, MotionSample {}, 0.01f);
	CHECK_NEAR(in.get(ModSource::TiltX), 0.5f, 1e-6);
	CHECK_NEAR(in.get(ModSource::Tilt), 0.0f, 1e-6);
	CHECK_NEAR(in.get(ModSource::Shake), 0.0f, 1e-6);
}

// ================================================================ smoothing

TEST(smoother_takes_first_value_and_follows_time_constant) {
	Smoother s;
	s.setTime(100.0f);
	CHECK_NEAR(s.process(0.0f, 0.01f), 0.0f, 1e-6); // first value as-is
	float v = 0.0f;
	for (int i = 0; i < 10; ++i) v = s.process(1.0f, 0.01f); // 100 ms
	CHECK_NEAR(v, 1.0f - std::exp(-1.0f), 1e-3);              // ~63%
	Smoother off;
	off.process(0.0f, 0.01f);
	CHECK_NEAR(off.process(1.0f, 0.01f), 1.0f, 1e-6);         // 0 ms = no smoothing
}

TEST(smoothing_is_frame_rate_independent) {
	Smoother fast, slow;
	fast.setTime(50.0f);
	slow.setTime(50.0f);
	fast.process(0.0f, 0.005f);
	slow.process(0.0f, 0.02f);
	float a = 0.0f, b = 0.0f;
	for (int i = 0; i < 40; ++i) a = fast.process(1.0f, 0.005f); // 200 ms at 200 Hz
	for (int i = 0; i < 10; ++i) b = slow.process(1.0f, 0.02f);  // 200 ms at 50 Hz
	CHECK_NEAR(a, b, 1e-4);
}

TEST(smoothing_bank_keeps_sources_separate) {
	SmoothingBank bank;
	bank.setTime(ModSource::Sensor1, 1000.0f);
	ControlInputs first;
	bank.process(first, 0.01f);
	ControlInputs in;
	in.setSensor(0, 1.0f);
	in.setSensor(1, 1.0f);
	bank.process(in, 0.01f);
	CHECK(in.sensor(0) < 0.05f);         // heavily smoothed
	CHECK_NEAR(in.sensor(1), 1.0f, 1e-6); // not smoothed
}

// =================================================================== motion

namespace {
// Accelerometer reading (gravity) for a device tilted by `degrees` about its Y axis.
Vec3 tiltedAboutY(float degrees) {
	float r = degrees / 57.29578f;
	return { std::sin(r), 0.0f, std::cos(r) };
}

MotionOutput settle(MotionProcessor & m, const Vec3 & g, int frames = 300) {
	MotionOutput out;
	for (int i = 0; i < frames; ++i) out = m.process(g.x, g.y, g.z, true, 0.01f);
	return out;
}
} // namespace

TEST(motion_angles_around_up) {
	Vec3 up { 0.0f, 0.0f, 1.0f };
	auto a = MotionProcessor::anglesFor(tiltedAboutY(30.0f), up);
	CHECK_NEAR(a.x, 30.0f, 0.1);
	CHECK_NEAR(a.y, 0.0f, 0.1);
	CHECK_NEAR(a.total, 30.0f, 0.1);
	CHECK_NEAR(MotionProcessor::signedToUnit(0.0f, 3.0f, 45.0f), 0.5f, 1e-6);
	CHECK_NEAR(MotionProcessor::signedToUnit(45.0f, 3.0f, 45.0f), 1.0f, 1e-6);
	CHECK_NEAR(MotionProcessor::signedToUnit(-90.0f, 3.0f, 45.0f), 0.0f, 1e-6);
	CHECK_NEAR(MotionProcessor::signedToUnit(2.0f, 3.0f, 45.0f), 0.5f, 1e-6); // dead zone
}

TEST(motion_zero_at_startup_uses_mounting_orientation) {
	MotionSettings s;
	s.zeroAtStartup = true;
	s.calibrationFrames = 10;
	s.deadzoneDegrees = 0.0f;
	MotionProcessor m;
	m.configure(s);
	m.beginCalibration();
	// Board mounted sideways: gravity along +x at rest.
	for (int i = 0; i < 10; ++i) m.process(1.0f, 0.0f, 0.0f, true, 0.01f);
	CHECK(!m.isCalibrating());
	MotionOutput rest = settle(m, { 1.0f, 0.0f, 0.0f });
	CHECK_NEAR(rest.tilt, 0.0f, 1e-3);
	CHECK_NEAR(rest.tiltX, 0.5f, 1e-3);
	CHECK_NEAR(rest.shake, 0.0f, 1e-3);
}

TEST(motion_absolute_reference_reports_tilt) {
	MotionSettings s;
	s.zeroAtStartup = false;
	s.upAxis = "+z";
	s.rangeDegrees = 45.0f;
	s.deadzoneDegrees = 0.0f;
	MotionProcessor m;
	m.configure(s);
	m.beginCalibration();
	MotionOutput out = settle(m, tiltedAboutY(22.5f));
	CHECK_NEAR(out.tilt, 0.5f, 0.01);
	CHECK(out.tiltX > 0.7f || out.tiltX < 0.3f); // tilted one way on X
	CHECK_NEAR(out.tiltY, 0.5f, 0.01);
	CHECK(axisFromId("-x").x == -1.0f);
}

TEST(motion_shake_rises_and_falls) {
	MotionSettings s;
	s.zeroAtStartup = false;
	s.shakeSensitivity = 0.5f;
	s.shakeReleaseMs = 100.0f;
	MotionProcessor m;
	m.configure(s);
	m.beginCalibration();
	settle(m, { 0.0f, 0.0f, 1.0f });
	MotionOutput jolt = m.process(0.6f, 0.0f, 1.0f, true, 0.01f);
	CHECK(jolt.shake > 0.9f);
	MotionOutput calm = settle(m, { 0.0f, 0.0f, 1.0f }, 200);
	CHECK(calm.shake < 0.05f);
}

TEST(legacy_accel_ids_map_to_tilt) {
	CHECK(modSourceFromId("accelX") == ModSource::TiltX);
	CHECK(modSourceFromId("accelZ") == ModSource::Tilt);
	CHECK(modSourceFromId("shake") == ModSource::Shake);
}

// ================================================================== button

TEST(button_single_double_triple_clicks) {
	ButtonClickDetector b;
	b.setClickTimeout(200);
	uint64_t t = 0;
	auto tap = [&](int count) {
		ButtonEvent last = ButtonEvent::None;
		for (int i = 0; i < count; ++i) {
			b.update(true, t); t += 50;
			b.update(false, t); t += 100;
		}
		for (int i = 0; i < 10 && last == ButtonEvent::None; ++i) {
			last = b.update(false, t);
			t += 50;
		}
		t += 1000;
		return last;
	};
	CHECK(tap(1) == ButtonEvent::SingleClick);
	CHECK(tap(2) == ButtonEvent::DoubleClick);
	CHECK(tap(3) == ButtonEvent::TripleClick);
}

TEST(button_long_and_very_long_press) {
	ButtonClickDetector b;
	b.update(true, 0);
	CHECK(b.update(false, 3500) == ButtonEvent::LongPress);
	b.update(true, 10000);
	CHECK(b.update(true, 15900) == ButtonEvent::None);
	CHECK(b.update(true, 16000) == ButtonEvent::VeryLongPress); // fires while still held
	CHECK(b.update(true, 18000) == ButtonEvent::None);          // only once per press
	CHECK(b.update(false, 18500) == ButtonEvent::None);         // the release adds nothing
	CHECK(b.update(false, 20000) == ButtonEvent::None);         // nothing left pending
}

// ============================================================== hit gesture

TEST(hit_gesture_counts_quick_pumps) {
	GestureSettings g;
	g.requiredHits = 3;
	g.hitThreshold = 0.25f;
	g.troughThreshold = 0.08f;
	g.maxPeakMs = 200;
	g.maxTroughMs = 200;
	g.minSensorsPerHit = 2;
	HitGestureDetector d;
	d.configure(g);

	ControlInputs squeeze;
	squeeze.setSensor(0, 0.6f);
	squeeze.setSensor(3, 0.6f);
	ControlInputs released;

	uint64_t t = 0;
	bool fired = false;
	for (int hit = 0; hit < 3; ++hit) {
		fired |= d.update(squeeze, t); t += 100;
		fired |= d.update(released, t); t += 100;
	}
	CHECK(fired);
	CHECK(d.hitsCounted() == 0); // reset after firing
}

TEST(hit_gesture_ignores_slow_squeezes_and_single_balls) {
	GestureSettings g;
	g.requiredHits = 2;
	g.minSensorsPerHit = 2;
	HitGestureDetector d;
	d.configure(g);

	ControlInputs one;
	one.setSensor(0, 1.0f);
	ControlInputs two = one;
	two.setSensor(1, 1.0f);
	ControlInputs released;

	uint64_t t = 0;
	CHECK(!d.update(one, t)); // only one ball: not a hit
	t += 100;
	CHECK(!d.update(two, t)); // starts a peak
	t += 1000;
	CHECK(!d.update(two, t)); // held too long: reset
	CHECK(d.hitsCounted() == 0);
	CHECK(!d.update(released, t + 10));
}

// ============================================================ mode controller

namespace {
struct RecordingActions : ModeActions {
	std::vector<std::string> log;
	void playNarration() override { log.push_back("play"); }
	void pauseNarration() override { log.push_back("pause"); }
	void stopNarration() override { log.push_back("stop"); }
	void setNarrationGlitch(bool active) override { log.push_back(active ? "glitch on" : "glitch off"); }
	void modeChanged(Mode mode) override { log.push_back(std::string("mode ") + modeName(mode)); }
};
} // namespace

TEST(mode_goes_straight_to_granular_without_narration) {
	RecordingActions actions;
	ModeController mc(actions);
	NarrationSettings n;
	n.enabled = false;
	mc.start(n, true, 0);
	CHECK(mc.mode() == Mode::Granular);
}

TEST(mode_full_narration_cycle) {
	RecordingActions actions;
	ModeController mc(actions);
	NarrationSettings n;
	n.enabled = true;
	n.startWithSensor = true;
	n.glitchThreshold = 0.1f;
	n.glitchStrand = 0.1f;
	mc.start(n, true, 0);
	CHECK(mc.mode() == Mode::WaitForNarration);

	ControlInputs idle;
	ControlInputs pressed;
	pressed.setSensor(2, 0.5f);

	mc.update(idle, {}, 10);
	CHECK(mc.mode() == Mode::WaitForNarration);
	mc.update(pressed, {}, 20);
	CHECK(mc.mode() == Mode::PlayNarration);
	mc.update(pressed, { 0.1f, false }, 25); // the starting squeeze does not glitch
	CHECK(mc.mode() == Mode::PlayNarration);

	mc.update(idle, { 0.4f, false }, 30);
	mc.update(pressed, { 0.5f, false }, 40);
	CHECK(mc.mode() == Mode::NarrationGlitch);
	CHECK(mc.glitchSensor() == 2);
	mc.update(pressed, { 0.5f, false }, 50);
	CHECK_NEAR(mc.glitchPosition(), 0.45f, 1e-5); // 0.5 - 0.1 * (1 - 0.5)

	mc.update(idle, { 0.5f, false }, 60);
	CHECK(mc.mode() == Mode::PlayNarration);
	mc.update(idle, { 1.0f, true }, 70);
	CHECK(mc.mode() == Mode::Granular);
	CHECK(actions.log.back() == "mode granular");
}

TEST(mode_auto_start_after_delay) {
	RecordingActions actions;
	ModeController mc(actions);
	NarrationSettings n;
	n.enabled = true;
	n.startWithSensor = false;
	n.autoStartDelayMs = 1000;
	mc.start(n, true, 0);
	mc.update({}, {}, 999);
	CHECK(mc.mode() == Mode::WaitForNarration);
	mc.update({}, {}, 1000);
	CHECK(mc.mode() == Mode::PlayNarration);
}

TEST(mode_skip_narration) {
	RecordingActions actions;
	ModeController mc(actions);
	NarrationSettings n;
	n.enabled = true;
	mc.start(n, true, 0);
	mc.skipNarration();
	CHECK(mc.mode() == Mode::Granular);
}

TEST(mode_missing_narration_file_goes_to_granular) {
	RecordingActions actions;
	ModeController mc(actions);
	NarrationSettings n;
	n.enabled = true;
	mc.start(n, false, 0);
	CHECK(mc.mode() == Mode::Granular);
}

// =================================================== simulator / playhead / leds

TEST(simulator_ramp_rises_and_falls_once) {
	SensorSimulator sim;
	SensorSimulator::RampSettings r;
	r.speed = 1.0f;
	r.extent = 1.0f;
	sim.setRamp(r);
	sim.startRamp();
	auto v = sim.update(0.5f);
	CHECK_NEAR(v[0], 0.5f, 1e-6);
	CHECK_NEAR(v[1], 0.0f, 1e-6);
	sim.update(0.6f); // reaches the top
	sim.update(2.0f); // back to zero
	CHECK(!sim.rampRunning());
}

TEST(simulator_manual_levels) {
	SensorSimulator sim;
	sim.setManual(4, 0.7f);
	CHECK_NEAR(sim.update(0.01f)[4], 0.7f, 1e-6);
}

TEST(playhead_moves_only_while_pressed_and_stops_at_end) {
	Playhead p;
	p.advance(1.0f, false, 0.5f);
	CHECK_NEAR(p.position(), 0.0f, 1e-6);
	p.advance(1.0f, true, 0.5f);
	CHECK_NEAR(p.position(), 0.5f, 1e-6);
	p.advance(10.0f, true, 0.5f);
	CHECK_NEAR(p.position(), Playhead::kDefaultEnd, 1e-6);
	p.rewind();
	CHECK_NEAR(p.position(), 0.0f, 1e-6);
}

TEST(led_preset_colours_are_steady_and_never_blink) {
	// A preset's colour must never flash: blinkMs is always 0, and the
	// resolved colour at any two times must be identical.
	for (int i = 0; i < 6; ++i) {
		LedPattern p = LedPattern::forPreset(i);
		CHECK(p.blinkMs == 0);
		CHECK(p.blue || p.red); // never fully off
		LedPattern a = p.at(0);
		LedPattern b = p.at(123456);
		CHECK(a.blue == b.blue && a.red == b.red);
	}
}

TEST(led_preset_colours_cycle_through_three_and_repeat) {
	CHECK(LedPattern::forPreset(0).blue && !LedPattern::forPreset(0).red);  // blue
	CHECK(LedPattern::forPreset(1).blue && LedPattern::forPreset(1).red);   // purple
	CHECK(!LedPattern::forPreset(2).blue && LedPattern::forPreset(2).red);  // red
	CHECK(LedPattern::forPreset(3).blue == LedPattern::forPreset(0).blue &&
		LedPattern::forPreset(3).red == LedPattern::forPreset(0).red); // cycle repeats
}

TEST(led_error_still_blinks_to_black) {
	LedPattern e = LedPattern::error();
	CHECK(e.blinkMs > 0);
	CHECK(e.at(0).red);
	CHECK(!e.at(static_cast<uint64_t>(e.blinkMs)).red);
}

// ================================================================ recording

TEST(recording_parses_lines) {
	RecordedFrame f;
	CHECK(!SensorPlayback::parseLine("time_ms,s1,s2,s3,s4,s5,s6", f));
	CHECK(!SensorPlayback::parseLine("# comment", f));
	CHECK(SensorPlayback::parseLine("120,1,2,3,4,5,2000", f));
	CHECK(f.timeMs == 120 && f.raw[0] == 1 && f.raw[5] == 1023);
	CHECK(!f.motion.valid);
	CHECK(SensorPlayback::parseLine("0,1,2,3,4,5,6,0.1,0.2,0.9", f));
	CHECK(f.motion.valid);
	CHECK_NEAR(f.motion.z, 0.9f, 1e-6);
}

TEST(recording_round_trip_and_playback_timing) {
	std::string path = (std::filesystem::temp_directory_path() / "gm_test_recording.csv").string();
	std::string error;
	SensorRecorder rec;
	CHECK(rec.open(path, error));
	rec.write(1000, { 1, 1, 1, 1, 1, 1 }, {});
	rec.write(1100, { 2, 2, 2, 2, 2, 2 }, {});
	rec.write(1200, { 3, 3, 3, 3, 3, 3 }, {});
	rec.close();

	SensorPlayback play;
	CHECK(play.load(path, error));
	CHECK(play.size() == 3);
	CHECK(play.durationMs() == 200);
	CHECK(play.frameAt(0, false).raw[0] == 1);
	CHECK(play.frameAt(150, false).raw[0] == 2);
	CHECK(play.frameAt(999, false).raw[0] == 3);
	CHECK(play.frameAt(201 + 150, true).raw[0] == 2); // looped
	std::filesystem::remove(path);
}

// ================================================================= settings

TEST(effect_catalog_is_consistent) {
	for (const EffectInfo & info : EffectCatalog::all()) {
		CHECK(!info.params.empty());
		for (const ParamSpec & spec : info.params) {
			CHECK(spec.lowest <= spec.defaultValue && spec.defaultValue <= spec.highest);
		}
		EffectSettings e = EffectSettings::make(info.id);
		CHECK(e.params.size() == info.params.size());
	}
	CHECK(EffectCatalog::find("nope") == nullptr);
}

TEST(grain_specs_match_settings) {
	CHECK(static_cast<int>(grainParamSpecs().size()) == GrainSettings::count());
	GrainSettings g;
	CHECK_NEAR(g.length.value, 500.0f, 1e-6);
	CHECK(&g.at(7) == &g.position);
}

TEST(preset_json_round_trip) {
	PresetSettings p;
	p.name = "Birds";
	p.playheadSpeed = 0.05f;
	p.slots[0].file = "BIRDS_1.wav";
	p.slots[0].window = WindowType::Sine;
	p.slots[0].gate = GateMode::Source;
	p.slots[0].gateSource = ModSource::Sensor2;
	p.slots[0].grain.pitch.source = ModSource::Sensor4;
	p.slots[0].grain.pitch.min = -7.0f;
	p.slots[0].effects.push_back(EffectSettings::make("filter"));
	p.slots[0].effects.back().params[0].value = 1234.0f;
	p.masterEffects.push_back(EffectSettings::make("reverb"));

	Warnings w;
	PresetSettings back = presetFromJson(toJson(p), w);
	CHECK(w.empty());
	CHECK(back.name == "Birds");
	CHECK(back.slots[0].file == "BIRDS_1.wav");
	CHECK(back.slots[0].window == WindowType::Sine);
	CHECK(back.slots[0].gate == GateMode::Source && back.slots[0].gateSource == ModSource::Sensor2);
	CHECK(back.slots[0].grain.pitch == p.slots[0].grain.pitch);
	CHECK(back.slots[0].effects.size() == 1);
	CHECK_NEAR(back.slots[0].effects[0].params[0].value, 1234.0f, 1e-3);
	CHECK(back.masterEffects.size() == 1 && back.masterEffects[0].type == "reverb");
}

TEST(device_json_round_trip) {
	DeviceSettings p;
	p.name = "Fable";
	p.sensors.curve = Curve::Quartic;
	p.audio.deviceName = "USB Audio";
	p.audio.masterGain = 0.5f;
	p.hardware.adcChannels = { 5, 4, 3, 2, 1, 0 };
	p.presetSwitchMinIntervalMs = 1234;
	Warnings w;
	DeviceSettings back = deviceFromJson(toJson(p), w);
	CHECK(w.empty());
	CHECK(back.name == "Fable");
	CHECK(back.sensors.curve == Curve::Quartic);
	CHECK(back.audio.deviceName == "USB Audio");
	CHECK_NEAR(back.audio.masterGain, 0.5f, 1e-6);
	CHECK(back.hardware.adcChannels[0] == 5);
	CHECK(back.presetSwitchMinIntervalMs == 1234);
	CHECK(!toJson(p).contains("narration")); // sound belongs to the presets
	CHECK(!toJson(p).contains("playMode"));
}

TEST(preset_keeps_play_mode_and_narration) {
	PresetSettings p;
	p.playMode = PlayMode::Accumulated;
	p.narration.enabled = true;
	p.narration.file = "Emi/narr.wav";
	Warnings w;
	PresetSettings back = presetFromJson(toJson(p), w);
	CHECK(w.empty());
	CHECK(back.playMode == PlayMode::Accumulated);
	CHECK(back.narration.enabled && back.narration.file == "Emi/narr.wav");
	PresetSettings plain;
	CHECK(toJson(plain)["narration"].size() == 1); // just {"enabled": false}
}

TEST(json_reader_is_forgiving) {
	Json bad = Json::parse(R"({
		"slots": [ { "file": 42, "grain": { "pitch": { "value": 99, "source": "elbow" } },
		             "effects": [ { "type": "flanger" }, { "type": "gain", "params": { "gain": 2 } } ] } ],
		"master": { "gain": "loud" }
	})");
	Warnings w;
	PresetSettings p = presetFromJson(bad, w);
	CHECK(!w.empty());
	CHECK(p.slots[0].file.empty());                       // wrong type: default kept
	CHECK_NEAR(p.slots[0].grain.pitch.value, 20.0f, 1e-6); // clamped to range
	CHECK(p.slots[0].grain.pitch.source == ModSource::None);
	CHECK(p.slots[0].effects.size() == 1);                // unknown effect dropped
	CHECK_NEAR(p.slots[0].effects[0].params[0].value, 2.0f, 1e-6); // plain number shorthand
	CHECK_NEAR(p.masterGain, 1.0f, 1e-6);
}

TEST(store_lists_presets_by_folder_in_natural_order) {
	namespace fs = std::filesystem;
	fs::path root = fs::temp_directory_path() / "gm_test_store";
	fs::remove_all(root);
	SettingsStore store(root.string());
	std::string error;
	PresetSettings p;
	for (const char * id : { "Zebra.json", "alpha.json", "Emi/emi_preset_10.json", "Emi/emi_preset_2.json",
			 "Chandra/x.json", "_old/ignored.json", "Emi/_draft.json" }) {
		p.name = id;
		CHECK(store.savePreset(id, p, error));
	}
	std::ofstream(root / "presets" / "notes.txt") << "not a preset";
	std::vector<PresetEntry> entries = store.listPresets();
	CHECK(entries.size() == 5);
	CHECK(entries[0].id == "alpha.json" && entries[0].folder.empty()); // main folder first
	CHECK(entries[1].id == "Zebra.json");
	CHECK(entries[2].folder == "Chandra");
	CHECK(entries[3].id == "Emi/emi_preset_2.json" && entries[3].folder == "Emi"); // 2 before 10
	CHECK(entries[4].id == "Emi/emi_preset_10.json");
	CHECK(store.listFolders() == std::vector<std::string>({ "Chandra", "Emi" }));

	DeviceSettings device;
	device.name = "Tester";
	CHECK(store.saveDevice(device, error));
	LoadedLibrary lib = store.loadLibrary();
	CHECK(lib.deviceFileFound && lib.device.name == "Tester");
	CHECK(lib.presets.size() == 5 && lib.presets[3].name == "Emi/emi_preset_2.json");
	CHECK(!fs::exists(store.deviceFilePath() + ".tmp"));
	CHECK(store.audioPath("Emi/a.wav") == (root / "audio" / "Emi" / "a.wav").lexically_normal().string());
	CHECK(store.newPresetId("Emi", "emi_preset_2") == "Emi/emi_preset_2 2.json"); // never overwrites
	CHECK(store.newPresetId("", "A/B: c") == "A_B_ c.json");
	DeviceSettings emi;
	emi.name = "Emi";
	emi.sensors.maxRaw = 1000;
	CHECK(SettingsStore::writeJsonFileAtomic(store.devicesDir() + "/Emi.json", toJson(emi), error));
	CHECK(store.listDeviceTemplates() == std::vector<std::string>({ "Emi" }));
	DeviceSettings loadedEmi;
	Warnings tw;
	CHECK(store.loadDeviceTemplate("Emi", loadedEmi, tw) && loadedEmi.sensors.maxRaw == 1000);
	CHECK(store.listPresets().size() == 5); // templates are not presets
	fs::remove_all(root);
}

TEST(store_reports_missing_and_broken_files) {
	namespace fs = std::filesystem;
	fs::path root = fs::temp_directory_path() / "gm_test_store_broken";
	fs::remove_all(root);
	fs::create_directories(root / "presets");
	std::ofstream(root / "device.json") << "{ not json";
	std::ofstream(root / "presets" / "bad.json") << "{ not json";
	SettingsStore store(root.string());
	LoadedLibrary lib = store.loadLibrary();
	CHECK(!lib.deviceFileFound);
	CHECK(lib.warnings.size() >= 2);
	CHECK(lib.presets.size() == 1); // defaults still give a playable preset
	fs::remove_all(root / "presets");
	CHECK(store.loadLibrary().presets.size() == 1); // no presets at all: one empty one
	fs::create_directories(root / "Fred");
	std::ofstream(root / "Fred" / "profile.json") << "{}";
	CHECK(store.hasOldLayout());                     // says it needs converting
	fs::remove_all(root);
}

TEST(natural_order_ignores_case_and_reads_numbers) {
	CHECK(SettingsStore::naturalLess("preset_2", "preset_10"));
	CHECK(!SettingsStore::naturalLess("preset_10", "preset_2"));
	CHECK(SettingsStore::naturalLess("alpha", "Beta"));
	CHECK(SettingsStore::naturalLess("a 01", "a 2"));
	CHECK(SettingsStore::entryFor("Emi/x.json").folder == "Emi");
	CHECK(SettingsStore::entryFor("x.json").folder.empty());
}

// ================================================================== options

TEST(options_defaults) {
	Options o = parseCommandLine({ "Gaugemancy" });
	CHECK(o.command == Command::Run);
	CHECK(o.sensors == SensorMode::Auto);
	CHECK(o.errors.empty());
}

TEST(options_parse_everything) {
	Options o = parseCommandLine({ "app", "--data", "/media/Data", "--preset", "Emi/emi_preset_1.json", "--headless",
		"--sensors", "replay:take.csv", "--no-loop", "--record", "out.csv", "--log", "verbose", "--benchmark", "5" });
	CHECK(o.errors.empty());
	CHECK(o.dataRoot == "/media/Data" && o.preset == "Emi/emi_preset_1.json" && o.headless);
	CHECK(o.sensors == SensorMode::Replay && o.replayFile == "take.csv" && !o.loopReplay);
	CHECK(o.recordFile == "out.csv" && o.logLevel == "verbose");
	CHECK(o.command == Command::Benchmark);
	CHECK_NEAR(o.benchmarkSeconds, 5.0f, 1e-6);
}

TEST(options_report_mistakes) {
	Options o = parseCommandLine({ "app", "--bogus", "--sensors", "elbow", "--data" });
	CHECK(o.errors.size() == 3);
	CHECK(parseCommandLine({ "app", "--profile", "Fred" }).errors.size() == 1); // gone: says what to use
	Options xcode = parseCommandLine({ "app", "-NSDocumentRevisionsDebugMode", "YES" });
	CHECK(xcode.errors.empty());
}

// ====================================================== gyro switch, sample rates

TEST(no_gyro_makes_motion_sources_unavailable) {
	ControlInputs in;
	in.set(ModSource::TiltX, 0.75f);
	in.setSensor(0, 0.5f);
	ModulatedParam p;
	p.value = 0.2f;
	p.min = 0.0f;
	p.max = 1.0f;
	p.source = ModSource::TiltX;
	CHECK_NEAR(p.resolve(in), 0.75f, 1e-6);
	in.motionAvailable = false;
	CHECK_NEAR(p.resolve(in), 0.2f, 1e-6);       // falls back to the fixed value
	CHECK(!in.isAvailable(ModSource::Shake));
	CHECK(!in.isActive(ModSource::TiltX));
	CHECK(in.isActive(ModSource::Sensor1));       // balls are unaffected
	CHECK(isMotionSource(ModSource::Tilt) && !isMotionSource(ModSource::Total));
}

TEST(sensor_processor_reports_gyro_setting) {
	MotionSettings motion;
	motion.enabled = false;
	SensorProcessor proc;
	proc.configure(SensorSettings {}, motion);
	ControlInputs in = proc.processNormalised({}, MotionSample { 0.5f, 0.0f, 0.8f, true }, 0.01f);
	CHECK(!in.motionAvailable);
	motion.enabled = true;
	proc.configure(SensorSettings {}, motion);
	CHECK(proc.processNormalised({}, MotionSample {}, 0.01f).motionAvailable);
}

TEST(sample_rate_is_kept_when_supported_else_nearest) {
	std::vector<int> rates = { 44100, 48000, 96000 };
	CHECK(pickSampleRate(rates, 48000) == 48000);
	CHECK(pickSampleRate(rates, 22050) == 44100);
	CHECK(pickSampleRate(rates, 46050) == 48000); // tie goes to the higher rate
	CHECK(pickSampleRate(rates, 192000) == 96000);
	CHECK(pickSampleRate({}, 12345) == 12345);     // unknown device: try what was asked
	CHECK(isSampleRateSupported(rates, 96000) && !isSampleRateSupported(rates, 88200));
}

int main() {
	return testing::runAll();
}

// ================================================================ idle detector

TEST(idle_detector_starts_stopped_and_runs_with_input) {
	IdleDetector d;
	CHECK(!d.running());
	CHECK(d.update(true, 0.0f, 0.01f));
	CHECK(d.running());
}

TEST(idle_detector_stops_after_the_hold_time_of_silence) {
	IdleDetector d;
	d.setHoldSeconds(1.0f);
	d.update(true, 0.5f, 0.01f);
	for (int i = 0; i < 99; ++i) CHECK(d.update(false, 0.0f, 0.01f));
	for (int i = 0; i < 2; ++i) d.update(false, 0.0f, 0.01f);
	CHECK(!d.running());
	CHECK(d.update(true, 0.0f, 0.01f)); // new input starts it again at once
}

TEST(idle_detector_waits_for_the_tail) {
	IdleDetector d;
	d.setHoldSeconds(0.5f);
	d.update(true, 0.5f, 0.01f);
	// A tail (or a delay echo) keeps restarting the silence timer.
	for (int i = 0; i < 400; ++i) {
		float tail = (i % 40 == 0) ? 0.01f : 0.0f;
		CHECK(d.update(false, tail, 0.01f));
	}
	for (int i = 0; i < 60; ++i) d.update(false, -0.00001f, 0.01f);
	CHECK(!d.running());
}

TEST(idle_detector_ignores_a_stalled_frame) {
	IdleDetector d;
	d.setHoldSeconds(1.0f);
	d.update(true, 0.5f, 0.01f);
	CHECK(d.update(false, 0.0f, 5.0f)); // one long frame counts as 0.1 s only
}

// ==================================================================== crossfade

TEST(crossfade_is_finished_until_started) {
	Crossfade f;
	CHECK(f.done());
	CHECK_NEAR(f.incomingGain(), 1.0f, 1e-6);
	CHECK_NEAR(f.outgoingGain(), 0.0f, 1e-6);
}

TEST(crossfade_keeps_equal_power_and_ends_exactly) {
	Crossfade f;
	f.start(1.0f);
	CHECK_NEAR(f.incomingGain(), 0.0f, 1e-6);
	CHECK_NEAR(f.outgoingGain(), 1.0f, 1e-6);
	for (int i = 0; i < 99; ++i) {
		f.advance(0.01f);
		float power = f.incomingGain() * f.incomingGain() + f.outgoingGain() * f.outgoingGain();
		CHECK_NEAR(power, 1.0f, 1e-4);
		CHECK(!f.done() || i >= 98);
	}
	for (int i = 0; i < 3; ++i) f.advance(0.01f);
	CHECK(f.done());
	CHECK(f.incomingGain() == 1.0f);
	CHECK(f.outgoingGain() == 0.0f);
}

TEST(crossfade_zero_length_is_a_cut_and_stalls_do_not_jump) {
	Crossfade cut;
	cut.start(0.0f);
	CHECK(cut.done());
	Crossfade f;
	f.start(2.0f);
	f.advance(30.0f); // a stalled frame counts as 0.1 s
	CHECK_NEAR(f.progress(), 0.05f, 1e-5);
}

TEST(device_json_keeps_preset_fade) {
	DeviceSettings p;
	CHECK(p.presetFadeMs == 1500);
	p.presetFadeMs = 2750;
	Warnings w;
	DeviceSettings back = deviceFromJson(toJson(p), w);
	CHECK(back.presetFadeMs == 2750);
	Json j = toJson(p);
	j["presetFadeMs"] = 999999;
	CHECK(deviceFromJson(j, w).presetFadeMs <= 10000);
}

// ============================================================ gyro + motion

namespace {
MotionSample gyroSample(const Vec3 & g, const Vec3 & rateDps) {
	MotionSample m;
	m.x = g.x;
	m.y = g.y;
	m.z = g.z;
	m.valid = true;
	m.gx = rateDps.x;
	m.gy = rateDps.y;
	m.gz = rateDps.z;
	m.gyroValid = true;
	return m;
}
} // namespace

TEST(gyro_bias_is_measured_during_calibration_and_removed) {
	MotionSettings s;
	s.calibrationFrames = 10;
	MotionProcessor m;
	m.configure(s);
	m.beginCalibration();
	Vec3 bias { 0.8f, -3.0f, -2.0f }; // the offsets measured on the bench
	for (int i = 0; i < 10; ++i) m.process(gyroSample({ 0, 0, 1 }, bias), 0.01f);
	CHECK_NEAR(m.gyroBias().x, 0.8f, 1e-4);
	CHECK_NEAR(m.gyroBias().y, -3.0f, 1e-4);
	MotionOutput out;
	for (int i = 0; i < 100; ++i) out = m.process(gyroSample({ 0, 0, 1 }, bias), 0.01f);
	CHECK_NEAR(out.spin, 0.0f, 1e-6);   // a still instrument does not spin
	CHECK_NEAR(out.twist, 0.5f, 1e-6);
	CHECK_NEAR(out.tilt, 0.0f, 1e-3);   // and the bias does not tilt it
}

TEST(gyro_spin_and_twist_follow_rotation) {
	MotionSettings s;
	s.calibrationFrames = 1;
	s.spinRangeDps = 200.0f;
	s.twistRangeDps = 100.0f;
	s.gyroDeadzoneDps = 0.0f;
	MotionProcessor m;
	m.configure(s);
	m.beginCalibration();
	m.process(gyroSample({ 0, 0, 1 }, {}), 0.01f);
	// Turning around the vertical (+z up) at 50 deg/s: half the twist range one way.
	MotionOutput out;
	for (int i = 0; i < 5; ++i) out = m.process(gyroSample({ 0, 0, 1 }, { 0, 0, 50 }), 0.01f);
	CHECK_NEAR(out.twist, 0.75f, 0.02);
	CHECK_NEAR(out.spin, 0.25f, 0.02);
	for (int i = 0; i < 5; ++i) out = m.process(gyroSample({ 0, 0, 1 }, { 0, 0, -50 }), 0.01f);
	CHECK_NEAR(out.twist, 0.25f, 0.02);
}

TEST(gyro_tilt_follows_rotation_before_the_accelerometer) {
	MotionSettings s;
	s.calibrationFrames = 1;
	s.deadzoneDegrees = 0.0f;
	s.rangeDegrees = 90.0f;
	s.gyroTimeMs = 100000.0f; // accelerometer correction practically off
	MotionProcessor m;
	m.configure(s);
	m.beginCalibration();
	m.process(gyroSample({ 0, 0, 1 }, {}), 0.01f);
	m.process(gyroSample({ 0, 0, 1 }, {}), 0.01f);
	// Rotate about -Y at 90 deg/s for 0.5 s (45 degrees) while the
	// accelerometer still says level: the gyro alone carries the tilt.
	MotionOutput out;
	for (int i = 0; i < 50; ++i) out = m.process(gyroSample({ 0, 0, 1 }, { 0, -90, 0 }), 0.01f);
	CHECK_NEAR(out.tilt, 0.5f, 0.03); // 45 of 90 degrees
}

TEST(gyro_free_samples_use_the_accelerometer_only) {
	MotionSettings s;
	s.calibrationFrames = 1;
	s.deadzoneDegrees = 0.0f;
	MotionProcessor m;
	m.configure(s);
	m.beginCalibration();
	m.process(0, 0, 1, true, 0.01f);
	MotionOutput out = settle(m, tiltedAboutY(30.0f));
	CHECK(out.tilt > 0.5f);
	CHECK_NEAR(out.spin, 0.0f, 1e-6);
	CHECK_NEAR(out.twist, 0.5f, 1e-6);
}

TEST(motion_sources_unavailable_without_a_sensor) {
	SensorProcessor proc;
	proc.configure(SensorSettings {}, MotionSettings {});
	proc.setMotionPresent(false);
	ControlInputs in = proc.processNormalised({}, MotionSample {}, 0.01f);
	CHECK(!in.isAvailable(ModSource::Spin));
	CHECK(!in.isAvailable(ModSource::Twist));
	CHECK(in.isAvailable(ModSource::Sensor1));
	proc.setMotionPresent(true);
	CHECK(proc.processNormalised({}, MotionSample {}, 0.01f).isAvailable(ModSource::Twist));
	CHECK(modSourceFromId("spin") == ModSource::Spin);
	CHECK(modSourceId(ModSource::Twist) == "twist");
	CHECK(isMotionSource(ModSource::Spin));
}

TEST(recording_keeps_gyro_and_reads_old_files) {
	RecordedFrame f;
	CHECK(SensorPlayback::parseLine("10,1,2,3,4,5,6,0.1,0.2,0.9,5,-6,7", f));
	CHECK(f.motion.gyroValid);
	CHECK_NEAR(f.motion.gz, 7.0f, 1e-6);
	RecordedFrame old;
	CHECK(SensorPlayback::parseLine("10,1,2,3,4,5,6,0.1,0.2,0.9", old));
	CHECK(old.motion.valid);
	CHECK(!old.motion.gyroValid);
}

// =================================================================== I2C ---

TEST(i2c_settings_round_trip_and_default_off) {
	DeviceSettings p;
	CHECK(!p.hardware.i2c.enabled); // units without the hardware: nothing opened
	p.hardware.i2c.enabled = true;
	p.hardware.i2c.imuAddress = 0x6B;
	p.hardware.panel.brightness = 1;
	p.hardware.panel.lockHome = false;
	p.motion.spinRangeDps = 250.0f;
	Warnings w;
	DeviceSettings back = deviceFromJson(toJson(p), w);
	CHECK(w.empty());
	CHECK(back.hardware.i2c.enabled);
	CHECK(back.hardware.i2c.imuAddress == 0x6B);
	CHECK(back.hardware.panel.brightness == 1);
	CHECK(!back.hardware.panel.lockHome);
	CHECK_NEAR(back.motion.spinRangeDps, 250.0f, 1e-6);
	CHECK(!toJson(p)["hardware"].contains("accelAddress")); // the LIS3DH is gone
}

TEST(old_lis3dh_keys_are_ignored_but_the_bus_is_kept) {
	Json j = toJson(DeviceSettings {});
	j["hardware"].erase("i2c");
	j["hardware"]["accelerometer"] = true;
	j["hardware"]["accelAddress"] = 24;
	j["hardware"]["i2cBus"] = "/dev/i2c-3";
	Warnings w;
	DeviceSettings p = deviceFromJson(j, w);
	CHECK(w.empty());
	CHECK(!p.hardware.i2c.enabled);
	CHECK(p.hardware.i2c.bus == "/dev/i2c-3");
}

TEST(device_state_remembers_the_last_preset) {
	namespace fs = std::filesystem;
	fs::path dir = fs::temp_directory_path() / "gm_state_test";
	fs::remove_all(dir);
	fs::create_directories(dir);
	SettingsStore store(dir.string());
	CHECK(store.loadState().lastPreset.empty()); // no file yet
	DeviceState state;
	state.lastPreset = "Emi/emi_preset_2.json";
	std::string error;
	CHECK(store.saveState(state, error));
	CHECK(store.loadState().lastPreset == "Emi/emi_preset_2.json");
	std::ofstream(store.stateFilePath()) << R"({"lastPreset": 4})"; // the old numeric form
	CHECK(store.loadState().lastPreset.empty());
	fs::remove_all(dir);
}

TEST(background_jobs_run_in_order_and_replace_queued_duplicates) {
	BackgroundJobs jobs;
	std::vector<int> ran;
	std::mutex m;
	jobs.post("slow", [&] {
		std::this_thread::sleep_for(std::chrono::milliseconds(30));
		std::lock_guard<std::mutex> l(m);
		ran.push_back(0);
		return std::string();
	});
	for (int i = 1; i <= 5; ++i) {
		jobs.post("state", [&, i] {
			std::lock_guard<std::mutex> l(m);
			ran.push_back(i);
			return i == 5 ? std::string("last") : std::string();
		}, "state");
	}
	jobs.waitIdle();
	CHECK(ran.size() == 2);   // the slow one, then only the latest "state"
	CHECK(ran.back() == 5);
	auto results = jobs.takeResults();
	CHECK(results.size() == 2);
	CHECK(results.back().error == "last");
}

// ================================================================ screen ---

TEST(canvas_pixels_text_and_pages) {
	MonoCanvas c;
	c.pixel(3, 9);
	CHECK(c.pixelAt(3, 9));
	CHECK(c.page(1)[3] == 0x02); // row 9 = page 1, bit 1
	c.clear();
	int x = c.text(0, 0, "A");
	CHECK(x == MonoCanvas::kCharWidth);
	bool any = false;
	for (int y = 0; y < 8; ++y) for (int i = 0; i < 6; ++i) any = any || c.pixelAt(i, y);
	CHECK(any);
	CHECK(fitText("abcdef", 4) == "abc.");
	CHECK(fitText("abc", 4) == "abc");
}

namespace {
struct FakeHost : PanelHost {
	int presets = 4;
	int current = 0;
	int queued = -1;
	float device = 1.0f;
	float preset = 1.0f;
	bool calibratingNow = false;
	int calibrations = 0;
	int gyroZeros = 0;
	int saves = 0;
	int speaker = 0;
	bool shutdown = false;
	ControlInputs inputs;
	PanelSettings panel;

	int presetCount() const override { return presets; }
	std::string presetName(int i) const override { return "Preset " + std::to_string(i + 1); }
	std::vector<std::string> folders; ///< per preset; empty = all in the main folder
	std::string presetFolder(int i) const override { return i < static_cast<int>(folders.size()) ? folders[i] : ""; }
	int currentPreset() const override { return current; }
	int queuedPreset() const override { return queued; }
	bool presetFading() const override { return false; }
	void choosePreset(int i) override { current = i; }
	float deviceGain() const override { return device; }
	void setDeviceGain(float g) override { device = g; }
	float presetGain() const override { return preset; }
	void setPresetGain(float g) override { preset = g; }
	float outputLevel() const override { return 0.5f; }
	const ControlInputs & controlInputs() const override { return inputs; }
	RawSensorFrame rawSensors() const override { return {}; }
	RawSensorFrame zeroPoints() const override { return {}; }
	MotionSample motionSample() const override { return {}; }
	bool motionPresent() const override { return true; }
	void startCalibration() override { ++calibrations; calibratingNow = true; }
	bool calibrating() const override { return calibratingNow; }
	void startGyroCalibration() override { ++gyroZeros; }
	bool calibratingGyro() const override { return false; }
	std::string modeName() const override { return "granular"; }
	bool narrationActive() const override { return false; }
	void skipNarrationNow() override {}
	void toggleSpeaker() override { ++speaker; }
	PanelSettings & panelSettings() override { return panel; }
	void saveSettings() override { ++saves; }
	std::vector<std::string> statusLines() const override { return { "line" }; }
	bool canShutDown() const override { return true; }
	void shutDown() override { shutdown = true; }
};

struct MenuDriver {
	PanelMenu menu;
	FakeHost host;
	uint64_t now = 1000;
	bool held = false;

	void step(PanelInput in, uint64_t ms = 10) {
		now += ms;
		in.pushDown = in.pushDown || held;
		menu.update(in, now, host);
	}
	void turn(int n) { PanelInput in; in.turns = n; step(in); }
	void push() {
		PanelInput in;
		in.push = true;
		in.pushDown = true;
		step(in);
		step(PanelInput {}); // released
	}
	void hold(uint64_t ms) {
		PanelInput in;
		in.push = true;
		in.pushDown = true;
		step(in);
		held = true;
		for (uint64_t t = 0; t < ms; t += 10) step(PanelInput {});
		held = false;
		step(PanelInput {});
	}
	void back() { PanelInput in; in.back = true; step(in); }
};
} // namespace

TEST(menu_home_is_locked_until_the_knob_is_held) {
	MenuDriver d;
	d.step(PanelInput {});
	d.turn(3);
	d.push();
	CHECK(d.menu.screen() == PanelMenu::Screen::Home); // turning and a short push do nothing
	d.hold(1100);
	CHECK(d.menu.screen() == PanelMenu::Screen::Menu);
	CHECK(d.host.current == 0);                         // and nothing was changed on the way
	d.host.panel.lockHome = false;
	d.back();
	CHECK(d.menu.screen() == PanelMenu::Screen::Home);
	d.push();
	CHECK(d.menu.screen() == PanelMenu::Screen::Menu);  // unlocked: one push opens it
}

TEST(menu_choose_a_preset_from_the_list) {
	MenuDriver d;
	d.step(PanelInput {});
	d.hold(1100);
	d.turn(1); // Presets
	d.push();
	CHECK(d.menu.screen() == PanelMenu::Screen::Presets);
	d.turn(2); // from the current one (row 1) to preset 3
	d.push();
	CHECK(d.host.current == 2);
	CHECK(d.menu.screen() == PanelMenu::Screen::Home);
}

TEST(menu_presets_are_grouped_by_folder) {
	MenuDriver d;
	d.host.presets = 5;
	d.host.folders = { "", "", "Emi", "Emi", "Fred" };
	d.host.current = 3; // Emi's second preset
	d.step(PanelInput {});
	d.hold(1100);
	d.turn(1); // Presets
	d.push();
	CHECK(d.menu.screen() == PanelMenu::Screen::Presets);
	// < Back, preset 1, preset 2, Emi >, Fred >: starts on Emi, the folder playing.
	d.push();
	CHECK(d.menu.screen() == PanelMenu::Screen::Folder);
	d.turn(-1); // from Emi's second preset to its first
	d.push();
	CHECK(d.host.current == 2);
	CHECK(d.menu.screen() == PanelMenu::Screen::Home);
	d.hold(1100);
	d.turn(1);
	d.push();
	d.turn(1); // Emi > -> Fred >
	d.push();
	d.turn(1);
	d.push();
	CHECK(d.host.current == 4);
}

TEST(menu_big_text_wraps_and_long_names_slide) {
	CHECK(PanelMenu::wrap("Hold knob for menu", 10, 2) == std::vector<std::string>({ "Hold knob", "for menu" }));
	CHECK(PanelMenu::wrap("one two three four five", 10, 2).back() == "three fou."); // cut short: ends in "."
	CHECK(PanelMenu::wrap("Saved", 10, 2) == std::vector<std::string>({ "Saved" }));
	CHECK(PanelMenu::formatDbShort(0.5f) == "-6");
	MenuDriver d;
	d.step(PanelInput {});
	MonoCanvas c;
	d.menu.render(c, d.now, d.host);
	CHECK(d.menu.isLive());
	d.host.panel.lockHome = false;
	d.push();
	d.turn(4); // a short row in the menu: nothing slides
	d.menu.render(c, d.now, d.host);
	CHECK(!d.menu.isLive());
}

TEST(menu_volume_is_heard_at_once_and_saved_only_when_asked) {
	MenuDriver d;
	d.step(PanelInput {});
	d.hold(1100);
	d.turn(2); // Volume
	d.push();
	d.turn(1); // Device
	d.push();
	CHECK(d.menu.screen() == PanelMenu::Screen::Edit);
	d.turn(-6);
	CHECK_NEAR(PanelMenu::gainToDb(d.host.device), -6.0f, 0.01); // applied while turning
	d.push();                                                     // keep
	CHECK(d.menu.unsaved());
	CHECK(d.host.saves == 0);                                     // nothing written yet
	d.turn(1); // This preset
	d.push();
	d.turn(3);
	d.back();                                                     // undo
	CHECK_NEAR(d.host.preset, 1.0f, 1e-6);
	d.turn(1); // Save settings
	d.push();
	CHECK(d.host.saves == 1);
	CHECK(!d.menu.unsaved());
}

TEST(menu_recalibrate_counts_down_then_measures) {
	MenuDriver d;
	d.step(PanelInput {});
	d.hold(1100);
	d.turn(3); // Sensors
	d.push();
	d.turn(3); // Recalibrate
	d.push();
	CHECK(d.menu.screen() == PanelMenu::Screen::Calibrate);
	d.push(); // start: hands off
	CHECK(d.host.calibrations == 0);
	for (int i = 0; i < 310; ++i) d.step(PanelInput {});
	CHECK(d.host.calibrations == 1);
	d.host.calibratingNow = false;
	for (int i = 0; i < 400; ++i) d.step(PanelInput {});
	CHECK(d.menu.screen() == PanelMenu::Screen::Sensors);
}

TEST(menu_shut_down_needs_a_fresh_two_second_hold) {
	MenuDriver d;
	d.step(PanelInput {});
	d.hold(1100);
	d.turn(20); // to the last row: Shut down
	d.push();
	CHECK(d.menu.screen() == PanelMenu::Screen::ShutDown);
	CHECK(!d.host.shutdown);
	d.hold(1000);
	CHECK(!d.host.shutdown);
	d.hold(2100);
	CHECK(d.host.shutdown);
}

TEST(menu_screen_dims_sleeps_and_first_touch_only_wakes) {
	MenuDriver d;
	d.host.panel.dimSeconds = 30;
	d.host.panel.sleepSeconds = 60;
	d.step(PanelInput {});
	CHECK(d.menu.screenState(d.now, d.host.panel).on);
	CHECK(d.menu.screenState(d.now + 31000, d.host.panel).brightness == 0);
	CHECK(!d.menu.screenState(d.now + 61000, d.host.panel).on);
	d.host.panel.lockHome = false;
	d.now += 61000;
	d.push(); // wakes only
	CHECK(d.menu.screen() == PanelMenu::Screen::Home);
	d.push();
	CHECK(d.menu.screen() == PanelMenu::Screen::Menu);
}

TEST(menu_renders_every_screen_without_crashing) {
	MenuDriver d;
	MonoCanvas c;
	d.step(PanelInput {});
	d.menu.render(c, d.now, d.host);
	d.hold(1100);
	for (int row = 0; row < 12; ++row) {
		d.menu.render(c, d.now, d.host);
		d.turn(1);
	}
	CHECK(PanelMenu::formatDb(0.0f) == "off");
	CHECK(PanelMenu::formatDb(1.0f) == "+0dB");
	CHECK_NEAR(PanelMenu::dbToGain(-6.0f), 0.501f, 0.001);
}
