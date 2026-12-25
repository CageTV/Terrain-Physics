// SPDX-License-Identifier: GPL-3.0-only
// Settings page for the SKSE Menu Framework. It only reads and writes TerrainPhysics.ini;
// the plugin's own live reload applies the changes.

#include "PCH.h"

#include "Menu.h"

#include "SKSEMenuFramework.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>

namespace
{
	constexpr const char* kTerrainPhysicsIniPath = "Data/SKSE/Plugins/TerrainPhysics.ini";

struct Settings
{
	// Terrain deformation
	bool EnableTessellation = true;
	float TessellationMaxFactor = 64.0f;
	float TessellationTargetSpacing = 2.0f;
	bool EnableAuthoredMeshDeformation = true;
	float AuthoredMeshContactClearance = 16.0f;
	float SnowSeamTexels = 2.5f;
	bool EnableExtendedActorRange = true;
	float ActorStampDistance = 2304.0f;
	int ClipmapLevels = 2;
	// Snow
	float SnowRaiseHeight = 35.0f;
	float SnowTrenchDepth = 0.35f;
	float SnowRevealStrength = 0.4f;
	float BlendFullDepth = 4.0f;
	float BlendStrength = 0.45f;
	// Snow on roads
	bool ExcludeRoadSnow = true;
	float RoadSnowMarginTexels = -1.0f;
	float RoadSnowSeamTexels = 1.0f;
	int RoadSnowProbeBudget = 12;
	// Snow sparkle
	bool SnowSparkle = true;
	float SnowSparkleRate = 500.0f;
	float SnowSparkleFullSpeed = 350.0f;
	float SnowSparkleMinSpeed = 40.0f;
	float SnowSparkleSize = 1.0f;
	float SnowSparkleLife = 1.0f;
	float SnowSparkleThrow = 500.0f;
	float SnowSparkleRise = 100.0f;
	float SnowSparkleInherit = 1.0f;
	float SnowSparkleGravity = 500.0f;
	float SnowSparkleDrag = 4.2f;
	float SnowSparkleSwirl = 100.0f;
	float SnowSparkleBrightness = 0.5f;
	float SnowSparkleOpacity = 0.5f;
	float SnowSparkleShape = 1.0f;
	// Magic, shouts and explosions
	bool EnableMagicImpacts = true;
	bool EnableShoutImpacts = true;
	bool EnableExplosionImpacts = true;
	float MagicImpactRadius = 50.0f;
	float MagicImpactDepth = 10.0f;
	float ShoutImpactRange = 1200.0f;
	float ShoutImpactWidth = 1.0f;
	float ShoutImpactDepth = 35.0f;
	float ExplosionImpactRadiusScale = 0.5f;
	float ExplosionImpactMaxRadius = 256.0f;
	float ExplosionImpactDepth = 18.0f;
	float MagicImpactRimScale = 0.3f;
	float MagicImpactSnowMelt = 0.5f;
	float HeatMaxRadius = 256.0f;
	float ArrowImpactRadius = 6.0f;
	float ArrowImpactDepth = 2.0f;
	// Objects
	bool EnableObjectStamps = true;
	float ObjectStampInterval = 0.1f;
	float ObjectStampRadiusScale = 1.0f;
	float ObjectStampDepthScale = 5.0f;
	int ObjectFullSizeRadius = 80;
	int ObjectContactTolerance = 10;
	float ObjectSinkLimit = 60.0f;
	// Heat
	bool EnableHeatSources = true;
	std::string HeatKeywords = "hhsteps, fire, campfire, brazier, firepit, candle, torch, forge, smelt, hearth";
	float HeatRadius = 2.5f;
	float HeatRadiusScale = 1.0f;
	float HeatMeltPerSecond = 0.85f;
	float HeatMeltDepthScale = 0.80f;
	float HeatShoulder = 0.20f;
	bool HeatFromTorches = true;
	float HeatTorchRadius = 40.0f;
	float HeatTorchScale = 0.45f;
	// Weather
	bool EnableWeather = true;
	bool SnowRaiseWeather = false;
	float WeatherFillPerSecond = 0.06f;
	float WeatherSoftenHours = 1.0f;
	float WeatherFirmHours = 1.0f;
	float WeatherSnowSoften = 1.2f;
	float WeatherRainSoften = 1.2f;
	float WeatherCloudyFirmScale = 0.25f;
	float WeatherSoftDepthScale = 0.35f;
	float WeatherFirmDepthScale = 0.70f;
	float WeatherSoftDecayScale = 0.95f;
	float WeatherFirmDecayScale = 1.0f;
	// Blood on snow
	bool EnableBloodDecals = true;
	std::string BloodDecalTexturePrefixes = "blood,decalsblood,bigspatter";
	bool EnableBloodPools = true;
};
	Settings values;
	bool liveReload = true;
	std::filesystem::file_time_type readAt{};

	std::string_view TrimView(std::string_view a_text)
	{
		while (!a_text.empty() && (a_text.front() == ' ' || a_text.front() == '\t' || a_text.front() == '\r' || a_text.front() == '\n'))
			a_text.remove_prefix(1);
		while (!a_text.empty() && (a_text.back() == ' ' || a_text.back() == '\t' || a_text.back() == '\r' || a_text.back() == '\n'))
			a_text.remove_suffix(1);
		return a_text;
	}

	std::string ToLowerAscii(std::string_view a_text)
	{
		std::string out(a_text);
		for (char& c : out)
			if (c >= 'A' && c <= 'Z')
				c = static_cast<char>(c - 'A' + 'a');
		return out;
	}

	/** @brief Reads `a_key` from sectionless INI text; false when the key is absent. */
	bool FindValue(std::string_view a_content, std::string_view a_key, std::string& a_out)
	{
		const std::string wanted = ToLowerAscii(a_key);
		size_t pos = 0;
		while (pos < a_content.size()) {
			const size_t end = a_content.find('\n', pos);
			std::string_view line = end == std::string_view::npos ? a_content.substr(pos) : a_content.substr(pos, end - pos);
			pos = end == std::string_view::npos ? a_content.size() : end + 1;
			line = TrimView(line);
			if (line.empty() || line.front() == ';' || line.front() == '#')
				continue;
			const size_t eq = line.find('=');
			if (eq == std::string_view::npos)
				continue;
			if (ToLowerAscii(TrimView(line.substr(0, eq))) != wanted)
				continue;
			std::string_view value = TrimView(line.substr(eq + 1));
			if (const size_t comment = value.find(';'); comment != std::string_view::npos)
				value = TrimView(value.substr(0, comment));
			a_out = std::string(value);
			return true;
		}
		return false;
	}

	std::string FormatFloat(float a_value)
	{
		char buffer[32];
		std::snprintf(buffer, sizeof(buffer), "%.6g", a_value);
		return buffer;
	}

	bool ParseBool(const std::string& a_value)
	{
		return !a_value.empty() && (a_value[0] == '1' || a_value[0] == 't' || a_value[0] == 'T' || a_value[0] == 'y' || a_value[0] == 'Y');
	}

void ReadFromIni()
{
	std::ifstream stream(kTerrainPhysicsIniPath, std::ios::binary);
	if (!stream) {
		logger::warn("Menu: Could not read {}", kTerrainPhysicsIniPath);
		return;
	}
	std::string content((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());

	values = Settings{};

	const auto readBool = [&](const char* a_key, bool& a_out) {
		std::string v;
		if (FindValue(content, a_key, v) && !v.empty())
			a_out = ParseBool(v);
	};
	const auto readFloat = [&](const char* a_key, float& a_out) {
		std::string v;
		if (FindValue(content, a_key, v) && !v.empty()) {
			char* end = nullptr;
			const float f = std::strtof(v.c_str(), &end);
			if (end != v.c_str())
				a_out = f;
		}
	};
	const auto readInt = [&](const char* a_key, int& a_out) {
		std::string v;
		if (FindValue(content, a_key, v) && !v.empty()) {
			char* end = nullptr;
			const long n = std::strtol(v.c_str(), &end, 10);
			if (end != v.c_str())
				a_out = static_cast<int>(n);
		}
	};
	const auto readString = [&](const char* a_key, std::string& a_out) {
		std::string v;
		if (FindValue(content, a_key, v))
			a_out = v;
	};

	readBool("EnableLiveReload", liveReload);
	// Terrain deformation
	readBool("EnableTessellation", values.EnableTessellation);
	readFloat("TessellationMaxFactor", values.TessellationMaxFactor);
	readFloat("TessellationTargetSpacing", values.TessellationTargetSpacing);
	readBool("EnableAuthoredMeshDeformation", values.EnableAuthoredMeshDeformation);
	readFloat("AuthoredMeshContactClearance", values.AuthoredMeshContactClearance);
	readFloat("SnowSeamTexels", values.SnowSeamTexels);
	readBool("EnableExtendedActorRange", values.EnableExtendedActorRange);
	readFloat("ActorStampDistance", values.ActorStampDistance);
	readInt("ClipmapLevels", values.ClipmapLevels);
	// Snow
	readFloat("SnowRaiseHeight", values.SnowRaiseHeight);
	readFloat("SnowTrenchDepth", values.SnowTrenchDepth);
	readFloat("SnowRevealStrength", values.SnowRevealStrength);
	readFloat("BlendFullDepth", values.BlendFullDepth);
	readFloat("BlendStrength", values.BlendStrength);
	// Snow on roads
	readBool("ExcludeRoadSnow", values.ExcludeRoadSnow);
	readFloat("RoadSnowMarginTexels", values.RoadSnowMarginTexels);
	readFloat("RoadSnowSeamTexels", values.RoadSnowSeamTexels);
	readInt("RoadSnowProbeBudget", values.RoadSnowProbeBudget);
	// Snow sparkle
	readBool("SnowSparkle", values.SnowSparkle);
	readFloat("SnowSparkleRate", values.SnowSparkleRate);
	readFloat("SnowSparkleFullSpeed", values.SnowSparkleFullSpeed);
	readFloat("SnowSparkleMinSpeed", values.SnowSparkleMinSpeed);
	readFloat("SnowSparkleSize", values.SnowSparkleSize);
	readFloat("SnowSparkleLife", values.SnowSparkleLife);
	readFloat("SnowSparkleThrow", values.SnowSparkleThrow);
	readFloat("SnowSparkleRise", values.SnowSparkleRise);
	readFloat("SnowSparkleInherit", values.SnowSparkleInherit);
	readFloat("SnowSparkleGravity", values.SnowSparkleGravity);
	readFloat("SnowSparkleDrag", values.SnowSparkleDrag);
	readFloat("SnowSparkleSwirl", values.SnowSparkleSwirl);
	readFloat("SnowSparkleBrightness", values.SnowSparkleBrightness);
	readFloat("SnowSparkleOpacity", values.SnowSparkleOpacity);
	readFloat("SnowSparkleShape", values.SnowSparkleShape);
	// Magic, shouts and explosions
	readBool("EnableMagicImpacts", values.EnableMagicImpacts);
	readBool("EnableShoutImpacts", values.EnableShoutImpacts);
	readBool("EnableExplosionImpacts", values.EnableExplosionImpacts);
	readFloat("MagicImpactRadius", values.MagicImpactRadius);
	readFloat("MagicImpactDepth", values.MagicImpactDepth);
	readFloat("ShoutImpactRange", values.ShoutImpactRange);
	readFloat("ShoutImpactWidth", values.ShoutImpactWidth);
	readFloat("ShoutImpactDepth", values.ShoutImpactDepth);
	readFloat("ExplosionImpactRadiusScale", values.ExplosionImpactRadiusScale);
	readFloat("ExplosionImpactMaxRadius", values.ExplosionImpactMaxRadius);
	readFloat("ExplosionImpactDepth", values.ExplosionImpactDepth);
	readFloat("MagicImpactRimScale", values.MagicImpactRimScale);
	readFloat("MagicImpactSnowMelt", values.MagicImpactSnowMelt);
	readFloat("HeatMaxRadius", values.HeatMaxRadius);
	readFloat("ArrowImpactRadius", values.ArrowImpactRadius);
	readFloat("ArrowImpactDepth", values.ArrowImpactDepth);
	// Objects
	readBool("EnableObjectStamps", values.EnableObjectStamps);
	readFloat("ObjectStampInterval", values.ObjectStampInterval);
	readFloat("ObjectStampRadiusScale", values.ObjectStampRadiusScale);
	readFloat("ObjectStampDepthScale", values.ObjectStampDepthScale);
	readInt("ObjectFullSizeRadius", values.ObjectFullSizeRadius);
	readInt("ObjectContactTolerance", values.ObjectContactTolerance);
	readFloat("ObjectSinkLimit", values.ObjectSinkLimit);
	// Heat
	readBool("EnableHeatSources", values.EnableHeatSources);
	readString("HeatKeywords", values.HeatKeywords);
	readFloat("HeatRadius", values.HeatRadius);
	readFloat("HeatRadiusScale", values.HeatRadiusScale);
	readFloat("HeatMeltPerSecond", values.HeatMeltPerSecond);
	readFloat("HeatMeltDepthScale", values.HeatMeltDepthScale);
	readFloat("HeatShoulder", values.HeatShoulder);
	readBool("HeatFromTorches", values.HeatFromTorches);
	readFloat("HeatTorchRadius", values.HeatTorchRadius);
	readFloat("HeatTorchScale", values.HeatTorchScale);
	// Weather
	readBool("EnableWeather", values.EnableWeather);
	readBool("SnowRaiseWeather", values.SnowRaiseWeather);
	readFloat("WeatherFillPerSecond", values.WeatherFillPerSecond);
	readFloat("WeatherSoftenHours", values.WeatherSoftenHours);
	readFloat("WeatherFirmHours", values.WeatherFirmHours);
	readFloat("WeatherSnowSoften", values.WeatherSnowSoften);
	readFloat("WeatherRainSoften", values.WeatherRainSoften);
	readFloat("WeatherCloudyFirmScale", values.WeatherCloudyFirmScale);
	readFloat("WeatherSoftDepthScale", values.WeatherSoftDepthScale);
	readFloat("WeatherFirmDepthScale", values.WeatherFirmDepthScale);
	readFloat("WeatherSoftDecayScale", values.WeatherSoftDecayScale);
	readFloat("WeatherFirmDecayScale", values.WeatherFirmDecayScale);
	// Blood on snow
	readBool("EnableBloodDecals", values.EnableBloodDecals);
	readString("BloodDecalTexturePrefixes", values.BloodDecalTexturePrefixes);
	readBool("EnableBloodPools", values.EnableBloodPools);
}

void WriteKeys(const std::vector<std::pair<std::string, std::string>>& a_values)
{
	std::ifstream stream(kTerrainPhysicsIniPath, std::ios::binary);
	if (!stream) {
		logger::warn("Menu: Could not open {} for writing", kTerrainPhysicsIniPath);
		return;
	}
	const std::string content((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
	stream.close();

	const bool crlf = content.find("\r\n") != std::string::npos;
	std::vector<bool> written(a_values.size(), false);
	std::string out;
	out.reserve(content.size() + a_values.size() * 32);

	size_t pos = 0;
	while (pos < content.size()) {
		const size_t nl = content.find('\n', pos);
		const bool hasNewline = nl != std::string::npos;
		std::string line = hasNewline ? content.substr(pos, nl - pos) : content.substr(pos);
		pos = hasNewline ? nl + 1 : content.size();
		const bool hadCr = !line.empty() && line.back() == '\r';
		std::string bare = hadCr ? line.substr(0, line.size() - 1) : line;

		const std::string_view trimmed = TrimView(bare);
		if (!trimmed.empty() && trimmed.front() != ';' && trimmed.front() != '#') {
			if (const size_t eq = bare.find('='); eq != std::string::npos) {
				const std::string keyText = std::string(TrimView(std::string_view(bare).substr(0, eq)));
				const std::string lowerKey = ToLowerAscii(keyText);
				for (size_t i = 0; i < a_values.size(); ++i) {
					if (!written[i] && lowerKey == ToLowerAscii(a_values[i].first)) {
						bare = keyText + " = " + a_values[i].second;
						written[i] = true;
						break;
					}
				}
			}
		}

		out += bare;
		if (hadCr)
			out += '\r';
		if (hasNewline)
			out += '\n';
	}

	for (size_t i = 0; i < a_values.size(); ++i) {
		if (written[i])
			continue;
		if (!out.empty() && out.back() != '\n')
			out += crlf ? "\r\n" : "\n";
		out += a_values[i].first + " = " + a_values[i].second + (crlf ? "\r\n" : "\n");
	}

	std::ofstream output(kTerrainPhysicsIniPath, std::ios::binary | std::ios::trunc);
	if (!output) {
		logger::warn("Menu: Could not write {}", kTerrainPhysicsIniPath);
		return;
	}
	output.write(out.data(), static_cast<std::streamsize>(out.size()));
	output.close();
	if (!output)
		logger::warn("Menu: Failed to save {}", kTerrainPhysicsIniPath);
}

void WriteAll()
{
	const auto b = [](bool v) { return std::string(v ? "1" : "0"); };
	const auto f = [](float v) { return FormatFloat(v); };
	const auto i = [](int v) { return std::to_string(v); };

	WriteKeys({
		// Terrain deformation
		{ "EnableTessellation", b(values.EnableTessellation) },
		{ "TessellationMaxFactor", f(values.TessellationMaxFactor) },
		{ "TessellationTargetSpacing", f(values.TessellationTargetSpacing) },
		{ "EnableAuthoredMeshDeformation", b(values.EnableAuthoredMeshDeformation) },
		{ "AuthoredMeshContactClearance", f(values.AuthoredMeshContactClearance) },
		{ "SnowSeamTexels", f(values.SnowSeamTexels) },
		{ "EnableExtendedActorRange", b(values.EnableExtendedActorRange) },
		{ "ActorStampDistance", f(values.ActorStampDistance) },
		{ "ClipmapLevels", i(values.ClipmapLevels) },
		// Snow
		{ "SnowRaiseHeight", f(values.SnowRaiseHeight) },
		{ "SnowTrenchDepth", f(values.SnowTrenchDepth) },
		{ "SnowRevealStrength", f(values.SnowRevealStrength) },
		{ "BlendFullDepth", f(values.BlendFullDepth) },
		{ "BlendStrength", f(values.BlendStrength) },
		// Snow on roads
		{ "ExcludeRoadSnow", b(values.ExcludeRoadSnow) },
		{ "RoadSnowMarginTexels", f(values.RoadSnowMarginTexels) },
		{ "RoadSnowSeamTexels", f(values.RoadSnowSeamTexels) },
		{ "RoadSnowProbeBudget", i(values.RoadSnowProbeBudget) },
		// Snow sparkle
		{ "SnowSparkle", b(values.SnowSparkle) },
		{ "SnowSparkleRate", f(values.SnowSparkleRate) },
		{ "SnowSparkleFullSpeed", f(values.SnowSparkleFullSpeed) },
		{ "SnowSparkleMinSpeed", f(values.SnowSparkleMinSpeed) },
		{ "SnowSparkleSize", f(values.SnowSparkleSize) },
		{ "SnowSparkleLife", f(values.SnowSparkleLife) },
		{ "SnowSparkleThrow", f(values.SnowSparkleThrow) },
		{ "SnowSparkleRise", f(values.SnowSparkleRise) },
		{ "SnowSparkleInherit", f(values.SnowSparkleInherit) },
		{ "SnowSparkleGravity", f(values.SnowSparkleGravity) },
		{ "SnowSparkleDrag", f(values.SnowSparkleDrag) },
		{ "SnowSparkleSwirl", f(values.SnowSparkleSwirl) },
		{ "SnowSparkleBrightness", f(values.SnowSparkleBrightness) },
		{ "SnowSparkleOpacity", f(values.SnowSparkleOpacity) },
		{ "SnowSparkleShape", f(values.SnowSparkleShape) },
		// Magic, shouts and explosions
		{ "EnableMagicImpacts", b(values.EnableMagicImpacts) },
		{ "EnableShoutImpacts", b(values.EnableShoutImpacts) },
		{ "EnableExplosionImpacts", b(values.EnableExplosionImpacts) },
		{ "MagicImpactRadius", f(values.MagicImpactRadius) },
		{ "MagicImpactDepth", f(values.MagicImpactDepth) },
		{ "ShoutImpactRange", f(values.ShoutImpactRange) },
		{ "ShoutImpactWidth", f(values.ShoutImpactWidth) },
		{ "ShoutImpactDepth", f(values.ShoutImpactDepth) },
		{ "ExplosionImpactRadiusScale", f(values.ExplosionImpactRadiusScale) },
		{ "ExplosionImpactMaxRadius", f(values.ExplosionImpactMaxRadius) },
		{ "ExplosionImpactDepth", f(values.ExplosionImpactDepth) },
		{ "MagicImpactRimScale", f(values.MagicImpactRimScale) },
		{ "MagicImpactSnowMelt", f(values.MagicImpactSnowMelt) },
		{ "HeatMaxRadius", f(values.HeatMaxRadius) },
		{ "ArrowImpactRadius", f(values.ArrowImpactRadius) },
		{ "ArrowImpactDepth", f(values.ArrowImpactDepth) },
		// Objects
		{ "EnableObjectStamps", b(values.EnableObjectStamps) },
		{ "ObjectStampInterval", f(values.ObjectStampInterval) },
		{ "ObjectStampRadiusScale", f(values.ObjectStampRadiusScale) },
		{ "ObjectStampDepthScale", f(values.ObjectStampDepthScale) },
		{ "ObjectFullSizeRadius", i(values.ObjectFullSizeRadius) },
		{ "ObjectContactTolerance", i(values.ObjectContactTolerance) },
		{ "ObjectSinkLimit", f(values.ObjectSinkLimit) },
		// Heat
		{ "EnableHeatSources", b(values.EnableHeatSources) },
		{ "HeatKeywords", values.HeatKeywords },
		{ "HeatRadius", f(values.HeatRadius) },
		{ "HeatRadiusScale", f(values.HeatRadiusScale) },
		{ "HeatMeltPerSecond", f(values.HeatMeltPerSecond) },
		{ "HeatMeltDepthScale", f(values.HeatMeltDepthScale) },
		{ "HeatShoulder", f(values.HeatShoulder) },
		{ "HeatFromTorches", b(values.HeatFromTorches) },
		{ "HeatTorchRadius", f(values.HeatTorchRadius) },
		{ "HeatTorchScale", f(values.HeatTorchScale) },
		// Weather
		{ "EnableWeather", b(values.EnableWeather) },
		{ "SnowRaiseWeather", b(values.SnowRaiseWeather) },
		{ "WeatherFillPerSecond", f(values.WeatherFillPerSecond) },
		{ "WeatherSoftenHours", f(values.WeatherSoftenHours) },
		{ "WeatherFirmHours", f(values.WeatherFirmHours) },
		{ "WeatherSnowSoften", f(values.WeatherSnowSoften) },
		{ "WeatherRainSoften", f(values.WeatherRainSoften) },
		{ "WeatherCloudyFirmScale", f(values.WeatherCloudyFirmScale) },
		{ "WeatherSoftDepthScale", f(values.WeatherSoftDepthScale) },
		{ "WeatherFirmDepthScale", f(values.WeatherFirmDepthScale) },
		{ "WeatherSoftDecayScale", f(values.WeatherSoftDecayScale) },
		{ "WeatherFirmDecayScale", f(values.WeatherFirmDecayScale) },
		// Blood on snow
		{ "EnableBloodDecals", b(values.EnableBloodDecals) },
		{ "BloodDecalTexturePrefixes", values.BloodDecalTexturePrefixes },
		{ "EnableBloodPools", b(values.EnableBloodPools) },
	});
}

void WriteKey(const char* a_key, const std::string& a_value)
{
	WriteKeys({ { a_key, a_value } });
}

/** @brief Reads the file again when it changed since the last read. */
void RefreshFromDisk()
{
	std::error_code ec;
	const auto when = std::filesystem::last_write_time(kTerrainPhysicsIniPath, ec);
	if (!ec && when != readAt) {
		readAt = when;
		ReadFromIni();
	}
}

void HoverTip(const char* a_text)
{
	if (ImGuiMCP::IsItemHovered())
		ImGuiMCP::SetTooltip("%s", a_text);
}

void __stdcall Render()
{
	RefreshFromDisk();

	ImGuiMCP::TextWrapped("%s", "These controls edit Data/SKSE/Plugins/TerrainPhysics.ini. Terrain Physics reloads the file while EnableLiveReload is 1.");

	if (ImGuiMCP::Button("Reload from INI")) {
		ReadFromIni();
	}
	HoverTip("Reads TerrainPhysics.ini again.");
	ImGuiMCP::SameLine();
	if (ImGuiMCP::Button("Reset to Defaults")) {
		values = Settings{};
		WriteAll();
	}
	HoverTip("Writes the default values to TerrainPhysics.ini.");

	if (!liveReload) {
		ImGuiMCP::TextWrapped("%s", "EnableLiveReload is 0 in the INI file. Changes apply after the next game restart.");
	}

	const auto Check = [&](const char* a_label, bool& a_value, const char* a_key, const char* a_tooltip = nullptr) {
		if (ImGuiMCP::Checkbox(a_label, &a_value))
			WriteKey(a_key, a_value ? "1" : "0");
		if (a_tooltip)
			HoverTip(a_tooltip);
	};
	const auto Slider = [&](const char* a_label, float& a_value, float a_min, float a_max, const char* a_key, const char* a_format = "%.2f", const char* a_tooltip = nullptr) {
		ImGuiMCP::SliderFloat(a_label, &a_value, a_min, a_max, a_format, ImGuiMCP::ImGuiSliderFlags_AlwaysClamp);
		if (ImGuiMCP::IsItemDeactivatedAfterEdit())
			WriteKey(a_key, FormatFloat(a_value));
		if (a_tooltip)
			HoverTip(a_tooltip);
	};
	const auto SliderInt = [&](const char* a_label, int& a_value, int a_min, int a_max, const char* a_key, const char* a_tooltip = nullptr) {
		ImGuiMCP::SliderInt(a_label, &a_value, a_min, a_max, "%d", ImGuiMCP::ImGuiSliderFlags_AlwaysClamp);
		if (ImGuiMCP::IsItemDeactivatedAfterEdit())
			WriteKey(a_key, std::to_string(a_value));
		if (a_tooltip)
			HoverTip(a_tooltip);
	};
	const auto InputString = [&](const char* a_label, std::string& a_value, const char* a_key, const char* a_hint, const char* a_tooltip = nullptr) {
		char buffer[512]{};
		a_value.copy(buffer, sizeof(buffer) - 1);
		if (ImGuiMCP::InputTextWithHint(a_label, a_hint, buffer, sizeof(buffer)))
			a_value = buffer;
		if (ImGuiMCP::IsItemDeactivatedAfterEdit())
			WriteKey(a_key, a_value);
		if (a_tooltip)
			HoverTip(a_tooltip);
	};

	ImGuiMCP::Spacing();

	if (ImGuiMCP::CollapsingHeader("Terrain Deformation", ImGuiMCP::ImGuiTreeNodeFlags_DefaultOpen)) {
		Check("Enable Tessellation", values.EnableTessellation, "EnableTessellation",
			"Master switch for Terrain Physics terrain tessellation and deformation.");
		Slider("Tessellation Max Factor", values.TessellationMaxFactor, 8.0f, 128.0f, "TessellationMaxFactor", "%.1f",
			"Lower to 32 for a small speed boost. 64 is the default.");
		Slider("Tessellation Target Spacing", values.TessellationTargetSpacing, 0.5f, 8.0f, "TessellationTargetSpacing", "%.2f",
			"World units between tessellated points. 4.0 is a large speed boost; 2.0 is the default.");
		Check("Enable Authored Mesh Deformation", values.EnableAuthoredMeshDeformation, "EnableAuthoredMeshDeformation",
			"Lets snow meshes with the NMN_aSnow name or snow textures take dents.");
		Slider("Authored Mesh Contact Clearance", values.AuthoredMeshContactClearance, 0.0f, 64.0f, "AuthoredMeshContactClearance", "%.1f",
			"How far above a snow mesh a contact can be and still make a dent.");
		Slider("Snow Seam Texels", values.SnowSeamTexels, 0.0f, 16.0f, "SnowSeamTexels", "%.2f",
			"Softness of the edge between snow and other ground. 0 gives a hard edge.");
		Check("Enable Extended Actor Range", values.EnableExtendedActorRange, "EnableExtendedActorRange",
			"Lets animals and other actors farther away leave trails.");
		Slider("Actor Stamp Distance", values.ActorStampDistance, 512.0f, 8192.0f, "ActorStampDistance", "%.0f",
			"How far away actors still leave trails, in world units.");
		SliderInt("Clipmap Levels", values.ClipmapLevels, 1, 4, "ClipmapLevels",
			"Detail of the clipmap. 1 is lower detail with a small speed gain.");
	}

	if (ImGuiMCP::CollapsingHeader("Snow", ImGuiMCP::ImGuiTreeNodeFlags_DefaultOpen)) {
		Slider("Snow Raise Height", values.SnowRaiseHeight, 0.0f, 100.0f, "SnowRaiseHeight", "%.1f",
			"General height of the snow surface. 35 is about knee deep.");
		Slider("Snow Trench Depth", values.SnowTrenchDepth, 0.0f, 1.0f, "SnowTrenchDepth", "%.2f",
			"How deep legs go into the snow. 1 leaves bare ground.");
		Slider("Snow Reveal Strength", values.SnowRevealStrength, 0.0f, 1.0f, "SnowRevealStrength", "%.2f",
			"How strongly a footprint reveals the ground under the snow. Lower values show plain snow.");
		Slider("Blend Full Depth", values.BlendFullDepth, 0.0f, 32.0f, "BlendFullDepth", "%.1f");
		Slider("Blend Strength", values.BlendStrength, 0.0f, 1.0f, "BlendStrength", "%.2f");
	}

	if (ImGuiMCP::CollapsingHeader("Snow on Roads")) {
		Check("Exclude Road Snow", values.ExcludeRoadSnow, "ExcludeRoadSnow",
			"Removes snow from roads.");
		Slider("Road Snow Margin Texels", values.RoadSnowMarginTexels, -16.0f, 16.0f, "RoadSnowMarginTexels", "%.1f",
			"How close snow comes to the road. Negative values bring snow closer to the road.");
		Slider("Road Snow Seam Texels", values.RoadSnowSeamTexels, 0.0f, 4.0f, "RoadSnowSeamTexels", "%.1f",
			"Softness of the edge where snow meets the road. 0 gives a hard edge.");
		SliderInt("Road Snow Probe Budget", values.RoadSnowProbeBudget, 1, 64, "RoadSnowProbeBudget");
	}

	if (ImGuiMCP::CollapsingHeader("Snow Sparkle")) {
		Check("Snow Sparkle", values.SnowSparkle, "SnowSparkle",
			"Turns kicked snow particles on or off.");
		Slider("Flakes Per Second", values.SnowSparkleRate, 0.0f, 3000.0f, "SnowSparkleRate", "%.0f");
		Slider("Full Speed", values.SnowSparkleFullSpeed, 50.0f, 1000.0f, "SnowSparkleFullSpeed", "%.0f",
			"Speed at which the particle rate reaches its full value.");
		Slider("Minimum Speed", values.SnowSparkleMinSpeed, 0.0f, 400.0f, "SnowSparkleMinSpeed", "%.0f",
			"No flakes are thrown below this speed.");
		Slider("Flake Size", values.SnowSparkleSize, 0.1f, 5.0f, "SnowSparkleSize");
		Slider("Flake Life", values.SnowSparkleLife, 0.1f, 5.0f, "SnowSparkleLife", "%.2f",
			"How long one flake lives, in seconds.");
		Slider("Forward Throw", values.SnowSparkleThrow, 0.0f, 2000.0f, "SnowSparkleThrow", "%.0f");
		Slider("Rise", values.SnowSparkleRise, 0.0f, 1000.0f, "SnowSparkleRise", "%.0f");
		Slider("Velocity Inherit", values.SnowSparkleInherit, 0.0f, 1.0f, "SnowSparkleInherit", "%.2f",
			"How much of your own speed a flake carries away, from 0 to 1.");
		Slider("Gravity", values.SnowSparkleGravity, 0.0f, 2000.0f, "SnowSparkleGravity", "%.0f");
		Slider("Air Drag", values.SnowSparkleDrag, 0.0f, 20.0f, "SnowSparkleDrag", "%.2f");
		Slider("Swirl", values.SnowSparkleSwirl, 0.0f, 500.0f, "SnowSparkleSwirl", "%.0f",
			"Sideways wander of a flake on the way down.");
		Slider("Brightness", values.SnowSparkleBrightness, 0.0f, 2.0f, "SnowSparkleBrightness", "%.2f",
			"Multiplies the scene light. It is a scale, not an absolute value.");
		Slider("Opacity", values.SnowSparkleOpacity, 0.0f, 1.0f, "SnowSparkleOpacity", "%.2f");
		Slider("Shape", values.SnowSparkleShape, 0.0f, 1.0f, "SnowSparkleShape", "%.2f",
			"Strength of the ragged snowflake silhouette. 0 gives plain soft motes.");
	}

	if (ImGuiMCP::CollapsingHeader("Magic, Shouts and Explosions")) {
		Check("Enable Magic Impacts", values.EnableMagicImpacts, "EnableMagicImpacts");
		Check("Enable Shout Impacts", values.EnableShoutImpacts, "EnableShoutImpacts");
		Check("Enable Explosion Impacts", values.EnableExplosionImpacts, "EnableExplosionImpacts");
		Slider("Magic Impact Radius", values.MagicImpactRadius, 5.0f, 256.0f, "MagicImpactRadius", "%.0f");
		Slider("Magic Impact Depth", values.MagicImpactDepth, 0.0f, 64.0f, "MagicImpactDepth", "%.1f");
		Slider("Shout Impact Range", values.ShoutImpactRange, 100.0f, 5000.0f, "ShoutImpactRange", "%.0f");
		Slider("Shout Impact Width", values.ShoutImpactWidth, 0.1f, 5.0f, "ShoutImpactWidth", "%.2f");
		Slider("Shout Impact Depth", values.ShoutImpactDepth, 0.0f, 100.0f, "ShoutImpactDepth", "%.1f");
		Slider("Explosion Radius Scale", values.ExplosionImpactRadiusScale, 0.1f, 2.0f, "ExplosionImpactRadiusScale", "%.2f");
		Slider("Explosion Max Radius", values.ExplosionImpactMaxRadius, 32.0f, 1024.0f, "ExplosionImpactMaxRadius", "%.0f");
		Slider("Explosion Impact Depth", values.ExplosionImpactDepth, 0.0f, 100.0f, "ExplosionImpactDepth", "%.1f");
		Slider("Magic Rim Scale", values.MagicImpactRimScale, 0.0f, 2.0f, "MagicImpactRimScale", "%.2f");
		Slider("Magic Snow Melt", values.MagicImpactSnowMelt, 0.0f, 2.0f, "MagicImpactSnowMelt", "%.2f");
		Slider("Heat Max Radius", values.HeatMaxRadius, 32.0f, 1024.0f, "HeatMaxRadius", "%.0f");
		Slider("Arrow Impact Radius", values.ArrowImpactRadius, 0.0f, 32.0f, "ArrowImpactRadius", "%.1f");
		Slider("Arrow Impact Depth", values.ArrowImpactDepth, 0.0f, 16.0f, "ArrowImpactDepth", "%.1f");
	}

	if (ImGuiMCP::CollapsingHeader("Objects")) {
		Check("Enable Object Stamps", values.EnableObjectStamps, "EnableObjectStamps",
			"Dropped gear, spent arrows and thrown weapons press into the ground.");
		Slider("Object Stamp Interval", values.ObjectStampInterval, 0.01f, 2.0f, "ObjectStampInterval", "%.2f");
		Slider("Radius Scale", values.ObjectStampRadiusScale, 0.1f, 5.0f, "ObjectStampRadiusScale", "%.2f",
			"Multiplier on an object's own bound radius. Above 1 makes a dent wider than the object.");
		Slider("Depth Scale", values.ObjectStampDepthScale, 0.0f, 20.0f, "ObjectStampDepthScale", "%.2f");
		SliderInt("Full Size Radius", values.ObjectFullSizeRadius, 10, 256, "ObjectFullSizeRadius",
			"Radius at which an object presses to full depth.");
		SliderInt("Contact Tolerance", values.ObjectContactTolerance, 0, 100, "ObjectContactTolerance",
			"How far above the ground an object may sit and still count as touching it.");
		Slider("Sink Limit", values.ObjectSinkLimit, 0.0f, 300.0f, "ObjectSinkLimit", "%.0f",
			"How far below the snow an object may be and still leave a mark.");
	}

	if (ImGuiMCP::CollapsingHeader("Heat Sources")) {
		Check("Enable Heat Sources", values.EnableHeatSources, "EnableHeatSources");
		InputString("Heat Keywords", values.HeatKeywords, "HeatKeywords", "hhsteps, fire, campfire",
			"Comma-separated keywords that melt snow.");
		Slider("Heat Radius", values.HeatRadius, 0.5f, 16.0f, "HeatRadius", "%.2f");
		Slider("Heat Radius Scale", values.HeatRadiusScale, 0.0f, 5.0f, "HeatRadiusScale", "%.2f");
		Slider("Melt Per Second", values.HeatMeltPerSecond, 0.0f, 10.0f, "HeatMeltPerSecond", "%.2f");
		Slider("Melt Depth Scale", values.HeatMeltDepthScale, 0.0f, 3.0f, "HeatMeltDepthScale", "%.2f",
			"1 is ground level.");
		Slider("Heat Shoulder", values.HeatShoulder, 0.0f, 1.0f, "HeatShoulder", "%.2f",
			"Softness of the melted edge. Low values are soft.");
		Check("Heat From Torches", values.HeatFromTorches, "HeatFromTorches",
			"A torch in an actor's hand melts snow.");
		Slider("Torch Radius", values.HeatTorchRadius, 0.0f, 300.0f, "HeatTorchRadius", "%.0f");
		Slider("Torch Scale", values.HeatTorchScale, 0.0f, 2.0f, "HeatTorchScale", "%.2f");
	}

	if (ImGuiMCP::CollapsingHeader("Weather")) {
		Check("Enable Weather", values.EnableWeather, "EnableWeather",
			"Rain and snow soften the ground over time. Sun hardens it.");
		Check("Snow Raise Over Time", values.SnowRaiseWeather, "SnowRaiseWeather",
			"Snow accumulates over time. Needs Snow Raise Height of 50 or higher, or the snow stays shallow.");
		Slider("Fill Per Second", values.WeatherFillPerSecond, 0.0f, 1.0f, "WeatherFillPerSecond", "%.2f");
		Slider("Soften Hours", values.WeatherSoftenHours, 0.1f, 24.0f, "WeatherSoftenHours", "%.1f",
			"Game hours of precipitation to reach fully soft ground.");
		Slider("Firm Hours", values.WeatherFirmHours, 0.1f, 24.0f, "WeatherFirmHours", "%.1f",
			"Game hours of dry weather to reach fully firm ground.");
		Slider("Snow Soften", values.WeatherSnowSoften, 0.0f, 5.0f, "WeatherSnowSoften", "%.2f");
		Slider("Rain Soften", values.WeatherRainSoften, 0.0f, 5.0f, "WeatherRainSoften", "%.2f");
		Slider("Cloudy Firm Scale", values.WeatherCloudyFirmScale, 0.0f, 1.0f, "WeatherCloudyFirmScale", "%.2f",
			"How fast ground dries under cloud, as a fraction of clear weather.");
		Slider("Soft Depth Scale", values.WeatherSoftDepthScale, 0.0f, 2.0f, "WeatherSoftDepthScale", "%.2f",
			"Depth multiplier at fully soft ground. 1.0 turns depth modulation off.");
		Slider("Firm Depth Scale", values.WeatherFirmDepthScale, 0.0f, 2.0f, "WeatherFirmDepthScale", "%.2f");
		Slider("Soft Decay Scale", values.WeatherSoftDecayScale, 0.5f, 1.0f, "WeatherSoftDecayScale", "%.2f");
		Slider("Firm Decay Scale", values.WeatherFirmDecayScale, 0.5f, 1.0f, "WeatherFirmDecayScale", "%.2f");
	}

	if (ImGuiMCP::CollapsingHeader("Blood on Snow")) {
		Check("Enable Blood Decals", values.EnableBloodDecals, "EnableBloodDecals");
		InputString("Blood Decal Texture Prefixes", values.BloodDecalTexturePrefixes, "BloodDecalTexturePrefixes", "blood,decalsblood,bigspatter",
			"Comma-separated texture name prefixes that count as blood.");
		Check("Enable Blood Pools", values.EnableBloodPools, "EnableBloodPools");
	}

	ImGuiMCP::Spacing();
	ImGuiMCP::TextWrapped("%s", "Per-texture footprint depth, radius and edge shape are in TerrainPhysics/Surfaces.ini files, not on this page.");
}
}

void Menu::Register()
{
	if (!SKSEMenuFramework::IsInstalled()) {
		logger::info("SKSE Menu Framework not installed - settings stay in TerrainPhysics.ini");
		return;
	}
	SKSEMenuFramework::SetSection("Terrain Physics");
	SKSEMenuFramework::AddSectionItem("Settings", Render);
	logger::info("Settings page registered with SKSE Menu Framework");
}
