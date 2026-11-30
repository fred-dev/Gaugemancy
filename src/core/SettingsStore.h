#pragma once

// -----------------------------------------------------------------------------
// SettingsStore: loads and saves the device settings and the presets as JSON
// files and turns relative file names into full paths.
//
//   SettingsStore store("/media/Data");
//   LoadedLibrary lib = store.loadLibrary();
//   for (auto & w : lib.warnings) log(w);
//   std::string wav = store.audioPath("Emi/EDevice3Preset1A.wav");
//
// Layout (see Settings.h):
//   <root>/device.json, <root>/state.json
//   <root>/presets/*.json             the main folder
//   <root>/presets/<Folder>/*.json    one level of folders
//   <root>/audio/...                  samples, named relative to this folder
//   <root>/devices/<Name>.json        device templates (never read on their own)
//
// Presets are listed main folder first, then each folder; names in
// "natural" order (preset_2 before preset_10). Files and folders starting
// with '.' or '_' are ignored, so "_old" can hold presets that are not used.
//
// Saving writes to "<file>.tmp" and renames it over the original, so a power
// cut during a save leaves either the old or the new file, never half of one.
// -----------------------------------------------------------------------------

#include "SettingsJson.h"

#include <string>
#include <vector>

namespace gm {

struct LoadedLibrary {
	DeviceSettings device;
	std::vector<PresetEntry> entries;    ///< every preset found, in list order
	std::vector<PresetSettings> presets; ///< same order as entries (never empty)
	Warnings warnings;                   ///< everything odd found while loading
	bool deviceFileFound = false;
};

class SettingsStore {
public:
	SettingsStore() = default;
	explicit SettingsStore(std::string dataRoot) : dataRoot_(std::move(dataRoot)) {}

	void setDataRoot(const std::string & dataRoot) { dataRoot_ = dataRoot; }
	const std::string & dataRoot() const { return dataRoot_; }

	// ---- paths --------------------------------------------------------------
	std::string deviceFilePath() const;  ///< <root>/device.json
	std::string stateFilePath() const;   ///< <root>/state.json
	std::string presetsDir() const;      ///< <root>/presets
	std::string presetFilePath(const std::string & id) const; ///< <root>/presets/<id>
	std::string audioDir() const;        ///< <root>/audio
	std::string devicesDir() const;      ///< <root>/devices: device templates
	/// Full path of a sample. Absolute paths are returned unchanged.
	std::string audioPath(const std::string & file) const;

	// ---- loading ------------------------------------------------------------
	/// device.json; defaults (and a warning) when it is missing.
	DeviceSettings loadDevice(Warnings & warnings, bool * found = nullptr) const;
	/// Device templates: devices/<Name>.json, the settings each instrument was
	/// built with (one per performer). Names without ".json", in natural order.
	std::vector<std::string> listDeviceTemplates() const;
	bool loadDeviceTemplate(const std::string & name, DeviceSettings & out, Warnings & warnings) const;
	/// Every preset file, in list order (main folder first, then folders).
	std::vector<PresetEntry> listPresets() const;
	/// Folders under presets/ (not the main folder), in list order.
	std::vector<std::string> listFolders() const;
	PresetSettings loadPreset(const std::string & id, Warnings & warnings) const;
	/// The device and every preset. Missing files give defaults plus a
	/// warning; it never throws. With no preset at all, one default preset
	/// (not yet on disk) is returned.
	LoadedLibrary loadLibrary() const;
	/// The remembered run-time state (defaults if there is none).
	DeviceState loadState() const;
	/// True when the data folder still has the per-performer layout from
	/// before device.json ("<Name>/profile.json"): tools/migrate_to_device.py
	/// converts it.
	bool hasOldLayout() const;

	// ---- saving -------------------------------------------------------------
	bool saveDevice(const DeviceSettings & device, std::string & error) const;
	bool saveState(const DeviceState & state, std::string & error) const;
	bool savePreset(const std::string & id, const PresetSettings & preset, std::string & error) const;
	/// The device plus every preset.
	bool saveAll(const DeviceSettings & device, const std::vector<PresetEntry> & entries,
		const std::vector<PresetSettings> & presets, std::string & error) const;

	/// An id not used yet for a preset called `name` in `folder` ("" = main).
	std::string newPresetId(const std::string & folder, const std::string & name) const;

	// ---- helpers (public for tests and tools) -------------------------------
	static bool readJsonFile(const std::string & path, Json & out, std::string & error);
	static bool writeJsonFileAtomic(const std::string & path, const Json & json, std::string & error);
	static bool isAbsolutePath(const std::string & path);
	/// The entry for a preset id ("Emi/x.json" -> folder "Emi").
	static PresetEntry entryFor(const std::string & id);
	/// A file name for a preset name: no path separators or odd characters.
	static std::string fileNameFor(const std::string & name);
	/// "Natural" order, ignoring case: "preset_2" < "preset_10".
	static bool naturalLess(const std::string & a, const std::string & b);

private:
	std::string dataRoot_ = ".";
};

} // namespace gm
