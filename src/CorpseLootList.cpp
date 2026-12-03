// SPDX-License-Identifier: GPL-3.0-or-later
#include "PCH.h"

#include "CorpseLootList.h"

#include <algorithm>
#include <cwctype>
#include <filesystem>
#include <string>
#include <system_error>
#include <unordered_set>

namespace
{
	constexpr auto kFolder = L"Data/SKSE/Plugins/Livery/CorpseLoot";

	// Contract: game thread only; filled once by Load.
	std::unordered_set<RE::FormID> g_listed;

	// The folder's .json files, by name, so the log reads the same each start.
	std::vector<std::filesystem::path> ListFiles()
	{
		std::vector<std::filesystem::path> files;
		std::error_code                    error;
		for (std::filesystem::directory_iterator it{ std::filesystem::current_path() / kFolder, error }, end; !error && it != end; it.increment(error)) {
			std::error_code typeError;
			auto            extension = it->path().extension().wstring();
			std::ranges::transform(extension, extension.begin(), [](wchar_t a_char) { return static_cast<wchar_t>(std::towlower(a_char)); });
			if (it->is_regular_file(typeError) && extension == L".json") {
				files.push_back(it->path());
			}
		}
		std::ranges::sort(files);
		return files;
	}

	std::string NameOf(const std::filesystem::path& a_path)
	{
		const auto name = a_path.filename().u8string();
		return { name.begin(), name.end() };
	}

	// Adds the file's loaded armor to g_listed; returns how many it added.
	std::size_t ReadFile(const std::filesystem::path& a_path)
	{
		const auto  name = NameOf(a_path);
		std::string text;
		if (PieceFile::ReadText(a_path, text) != PieceFile::FileState::kText) {
			logger::warn("Left out CorpseLoot/{}: it cannot be read or is empty", name);
			return 0;
		}
		const auto json = nlohmann::json::parse(text, nullptr, false);
		if (json.is_discarded()) {
			logger::warn("Left out CorpseLoot/{}: it is not JSON", name);
			return 0;
		}
		const auto parsed = CorpseLootList::Parse(json);
		if (parsed.problem) {
			logger::warn("Left out CorpseLoot/{}: {}", name, *parsed.problem);
			return 0;
		}
		std::size_t added = 0;
		std::size_t unloaded = 0;
		for (const auto& item : parsed.items) {
			if (const auto* armor = PieceFile::ArmorOf(item)) {
				added += g_listed.insert(armor->GetFormID()).second ? 1 : 0;
			} else {
				++unloaded;
			}
		}
		if (parsed.skipped > 0 || unloaded > 0) {
			logger::info("CorpseLoot/{}: skipped {} entry(ies) that are not an item and {} item(s) not loaded", name, parsed.skipped, unloaded);
		}
		return added;
	}
}

namespace CorpseLootList
{
	void Load()
	{
		const auto  files = ListFiles();
		std::size_t total = 0;
		for (const auto& file : files) {
			total += ReadFile(file);
		}
		logger::info("Loaded {} corpse loot exception(s) from {} file(s) in CorpseLoot", total, files.size());
	}

	bool IsListed(std::uint32_t a_armor)
	{
		return g_listed.contains(a_armor);
	}
}
