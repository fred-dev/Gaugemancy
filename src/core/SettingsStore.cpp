#include "SettingsStore.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace gm {

// ------------------------------------------------------------------ paths --

namespace {
std::string join(const std::string & a, const std::string & b) {
	return (fs::path(a) / fs::path(b)).lexically_normal().string();
}

bool ignoredName(const std::string & name) {
	return name.empty() || name[0] == '.' || name[0] == '_';
}

bool isPresetFile(const fs::directory_entry & entry) {
	std::error_code ec;
	std::string name = entry.path().filename().string();
	return entry.is_regular_file(ec) && !ignoredName(name) && entry.path().extension() == ".json";
}

std::vector<std::string> sortedNatural(std::vector<std::string> names) {
	std::sort(names.begin(), names.end(), SettingsStore::naturalLess);
	return names;
}
} // namespace

std::string SettingsStore::deviceFilePath() const {
	return join(dataRoot_, "device.json");
}

std::string SettingsStore::stateFilePath() const {
	return join(dataRoot_, "state.json");
}

std::string SettingsStore::presetsDir() const {
	return join(dataRoot_, "presets");
}

std::string SettingsStore::presetFilePath(const std::string & id) const {
	return isAbsolutePath(id) ? id : join(presetsDir(), id);
}

std::string SettingsStore::audioDir() const {
	return join(dataRoot_, "audio");
}

std::string SettingsStore::devicesDir() const {
	return join(dataRoot_, "devices");
}

std::string SettingsStore::audioPath(const std::string & file) const {
	if (file.empty()) {
		return "";
	}
	return isAbsolutePath(file) ? file : join(audioDir(), file);
}

bool SettingsStore::isAbsolutePath(const std::string & path) {
	return fs::path(path).is_absolute();
}

PresetEntry SettingsStore::entryFor(const std::string & id) {
	PresetEntry entry;
	entry.id = id;
	size_t slash = id.find('/');
	if (slash != std::string::npos) entry.folder = id.substr(0, slash);
	return entry;
}

std::string SettingsStore::fileNameFor(const std::string & name) {
	std::string out;
	for (char c : name) {
		unsigned char u = static_cast<unsigned char>(c);
		if (std::isalnum(u) || c == ' ' || c == '_' || c == '-' || c == '(' || c == ')' || u >= 0x80) out += c;
		else out += '_';
	}
	// No leading/trailing spaces, and never hidden or ignored.
	while (!out.empty() && out.back() == ' ') out.pop_back();
	size_t start = out.find_first_not_of(" ._");
	out = start == std::string::npos ? std::string() : out.substr(start);
	return out.empty() ? std::string("Preset") : out;
}

bool SettingsStore::naturalLess(const std::string & a, const std::string & b) {
	size_t i = 0, j = 0;
	while (i < a.size() && j < b.size()) {
		unsigned char ca = static_cast<unsigned char>(a[i]);
		unsigned char cb = static_cast<unsigned char>(b[j]);
		if (std::isdigit(ca) && std::isdigit(cb)) {
			size_t ei = i, ej = j;
			while (ei < a.size() && std::isdigit(static_cast<unsigned char>(a[ei]))) ++ei;
			while (ej < b.size() && std::isdigit(static_cast<unsigned char>(b[ej]))) ++ej;
			std::string na = a.substr(i, ei - i), nb = b.substr(j, ej - j);
			na.erase(0, std::min(na.find_first_not_of('0'), na.size() - 1));
			nb.erase(0, std::min(nb.find_first_not_of('0'), nb.size() - 1));
			if (na.size() != nb.size()) return na.size() < nb.size();
			if (na != nb) return na < nb;
			i = ei;
			j = ej;
			continue;
		}
		int la = std::tolower(ca), lb = std::tolower(cb);
		if (la != lb) return la < lb;
		++i;
		++j;
	}
	if ((a.size() - i) != (b.size() - j)) return (a.size() - i) < (b.size() - j);
	return a < b; // same ignoring case: a stable, case-sensitive tie-break
}

// ------------------------------------------------------------- file i/o ----

bool SettingsStore::readJsonFile(const std::string & path, Json & out, std::string & error) {
	std::ifstream in(path, std::ios::binary);
	if (!in) {
		error = "cannot open " + path;
		return false;
	}
	std::stringstream buffer;
	buffer << in.rdbuf();
	// Comments are allowed so settings files can carry notes for the performers.
	out = Json::parse(buffer.str(), nullptr, false, true);
	if (out.is_discarded()) {
		error = path + " is not valid JSON";
		return false;
	}
	return true;
}

bool SettingsStore::writeJsonFileAtomic(const std::string & path, const Json & json, std::string & error) {
	std::error_code ec;
	fs::path target(path);
	if (target.has_parent_path()) {
		fs::create_directories(target.parent_path(), ec);
	}
	std::string temp = path + ".tmp";
	{
		std::ofstream out(temp, std::ios::binary | std::ios::trunc);
		if (!out) {
			error = "cannot write " + temp;
			return false;
		}
		out << json.dump(2) << "\n";
		out.flush();
		if (!out) {
			error = "write failed for " + temp;
			return false;
		}
	}
	fs::rename(temp, target, ec);
	if (ec) {
		error = "cannot replace " + path + ": " + ec.message();
		fs::remove(temp, ec);
		return false;
	}
	return true;
}

// -------------------------------------------------------------- loading ----

DeviceSettings SettingsStore::loadDevice(Warnings & warnings, bool * found) const {
	if (found) *found = false;
	Json json;
	std::string error;
	if (!readJsonFile(deviceFilePath(), json, error)) {
		warnings.push_back(error + " (using default device settings)");
		return DeviceSettings {};
	}
	if (found) *found = true;
	Warnings w;
	DeviceSettings device = deviceFromJson(json, w);
	for (auto & message : w) warnings.push_back("device.json " + message);
	return device;
}

std::vector<std::string> SettingsStore::listDeviceTemplates() const {
	std::vector<std::string> names;
	std::error_code ec;
	for (const auto & entry : fs::directory_iterator(devicesDir(), ec)) {
		if (isPresetFile(entry)) names.push_back(entry.path().stem().string());
	}
	return sortedNatural(names);
}

bool SettingsStore::loadDeviceTemplate(const std::string & name, DeviceSettings & out, Warnings & warnings) const {
	Json json;
	std::string error;
	if (!readJsonFile(join(devicesDir(), name + ".json"), json, error)) {
		warnings.push_back(error);
		return false;
	}
	Warnings w;
	out = deviceFromJson(json, w);
	for (auto & message : w) warnings.push_back("devices/" + name + ".json " + message);
	return true;
}

std::vector<std::string> SettingsStore::listFolders() const {
	std::vector<std::string> folders;
	std::error_code ec;
	for (const auto & entry : fs::directory_iterator(presetsDir(), ec)) {
		std::string name = entry.path().filename().string();
		if (entry.is_directory(ec) && !ignoredName(name)) folders.push_back(name);
	}
	return sortedNatural(folders);
}

std::vector<PresetEntry> SettingsStore::listPresets() const {
	std::vector<PresetEntry> entries;
	std::error_code ec;
	std::vector<std::string> files;
	for (const auto & entry : fs::directory_iterator(presetsDir(), ec)) {
		if (isPresetFile(entry)) files.push_back(entry.path().filename().string());
	}
	for (const std::string & file : sortedNatural(files)) entries.push_back(entryFor(file));
	for (const std::string & folder : listFolders()) {
		files.clear();
		for (const auto & entry : fs::directory_iterator(fs::path(presetsDir()) / folder, ec)) {
			if (isPresetFile(entry)) files.push_back(entry.path().filename().string());
		}
		for (const std::string & file : sortedNatural(files)) entries.push_back(entryFor(folder + "/" + file));
	}
	return entries;
}

PresetSettings SettingsStore::loadPreset(const std::string & id, Warnings & warnings) const {
	Json json;
	std::string error;
	if (!readJsonFile(presetFilePath(id), json, error)) {
		warnings.push_back(error + " (using an empty preset)");
		PresetSettings preset;
		preset.name = fs::path(id).stem().string();
		return preset;
	}
	Warnings w;
	PresetSettings preset = presetFromJson(json, w);
	for (auto & message : w) warnings.push_back(id + " " + message);
	return preset;
}

LoadedLibrary SettingsStore::loadLibrary() const {
	LoadedLibrary lib;
	lib.device = loadDevice(lib.warnings, &lib.deviceFileFound);
	if (hasOldLayout()) {
		lib.warnings.push_back("this data folder still has one folder per performer (profile.json): convert it with "
							   "tools/migrate_to_device.py");
	}
	lib.entries = listPresets();
	for (const PresetEntry & entry : lib.entries) {
		lib.presets.push_back(loadPreset(entry.id, lib.warnings));
	}
	if (lib.entries.empty()) {
		lib.warnings.push_back("no presets in " + presetsDir() + " (using one empty preset)");
		lib.entries.push_back(entryFor("Preset 1.json"));
		lib.presets.emplace_back();
		lib.presets.back().name = "Preset 1";
	}
	return lib;
}

DeviceState SettingsStore::loadState() const {
	Json json;
	std::string error;
	Warnings ignored; // a damaged state file just means "start from the first preset"
	if (!readJsonFile(stateFilePath(), json, error)) return DeviceState {};
	return stateFromJson(json, ignored);
}

bool SettingsStore::hasOldLayout() const {
	std::error_code ec;
	if (fs::exists(presetsDir(), ec)) return false;
	for (const auto & entry : fs::directory_iterator(dataRoot_, ec)) {
		if (entry.is_directory(ec) && fs::exists(entry.path() / "profile.json", ec)) return true;
	}
	return false;
}

// --------------------------------------------------------------- saving ----

bool SettingsStore::saveDevice(const DeviceSettings & device, std::string & error) const {
	return writeJsonFileAtomic(deviceFilePath(), toJson(device), error);
}

bool SettingsStore::saveState(const DeviceState & state, std::string & error) const {
	return writeJsonFileAtomic(stateFilePath(), toJson(state), error);
}

bool SettingsStore::savePreset(const std::string & id, const PresetSettings & preset, std::string & error) const {
	if (id.empty()) {
		error = "the preset has no file name";
		return false;
	}
	return writeJsonFileAtomic(presetFilePath(id), toJson(preset), error);
}

bool SettingsStore::saveAll(const DeviceSettings & device, const std::vector<PresetEntry> & entries,
	const std::vector<PresetSettings> & presets, std::string & error) const {
	if (!saveDevice(device, error)) {
		return false;
	}
	for (size_t i = 0; i < presets.size() && i < entries.size(); ++i) {
		if (!savePreset(entries[i].id, presets[i], error)) {
			return false;
		}
	}
	return true;
}

std::string SettingsStore::newPresetId(const std::string & folder, const std::string & name) const {
	std::string base = fileNameFor(name);
	std::string prefix = folder.empty() ? std::string() : fileNameFor(folder) + "/";
	std::error_code ec;
	std::string id = prefix + base + ".json";
	for (int n = 2; fs::exists(presetFilePath(id), ec); ++n) {
		id = prefix + base + " " + std::to_string(n) + ".json";
	}
	return id;
}

} // namespace gm
