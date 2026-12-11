// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <REL/REL.h>
#include <SKSE/SKSE.h>

#include <algorithm>
#include <cstdint>
#include <format>
#include <initializer_list>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

// The engine's functions and globals that a DLL uses, by Address Library ID. Each is declared once, by name, with its ID from each game version
// on: SE's Address Library numbers the functions of 1.5, AE's those of 1.6 and later, and where a later version changes a function, the
// Address Library can give it a new ID from that version on, which is one more entry:
//
//     inline const engine::Address kStartAlarm{ "StartAlarm", { { engine::kSE, 36553 }, { engine::kAE, 37554 } } };
//
// At plugin load, Resolve finds every declared address in the running version's Address Library, before anything is hooked or called.

namespace engine
{
	// The first version of each Address Library's numbering.
	inline constexpr REL::Version kSE{ 1, 5, 3, 0 };
	inline constexpr REL::Version kAE{ 1, 6, 317, 0 };

	// An Address Library ID, from a game version on, until the next entry's version.
	struct Since
	{
		REL::Version version;
		std::uint64_t id = 0;
	};

	class Address
	{
	public:
		Address(std::string_view a_name, std::initializer_list<Since> a_ids) :
			_name(a_name),
			_ids(a_ids)
		{
			Declared().push_back(this);
		}
		Address(const Address&) = delete;
		Address& operator=(const Address&) = delete;

		std::string_view Name() const { return _name; }

		// The ID of the entry with the latest version at or before a_version; 0 if there is none.
		std::uint64_t Id(const REL::Version& a_version) const
		{
			const Since* found = nullptr;
			for (const auto& since : _ids) {
				if (since.version <= a_version && (!found || found->version < since.version)) {
					found = &since;
				}
			}
			return found ? found->id : 0;
		}

		// The address, once Resolve found it; As gives it as a pointer to a function or global of type T.
		std::uintptr_t Get() const
		{
			if (!_address) {
				SKSE::stl::report_and_fail(std::format("{} is used without its address: Resolve didn't run, or didn't find it", _name));
			}
			return _address;
		}
		template <class T>
		T* As() const
		{
			return reinterpret_cast<T*>(Get());
		}

		// Every address the DLL declares.
		static std::vector<Address*>& Declared()
		{
			static std::vector<Address*> declared;
			return declared;
		}

	private:
		friend std::string Resolve();

		std::string_view _name;
		std::vector<Since> _ids;
		std::uintptr_t _address = 0;
	};

	// Finds every declared address in the running version's Address Library. Returns the names of those it doesn't find, sorted and separated
	// by commas, or "" if it finds all: otherwise the DLL uses none of its addresses.
	inline std::string Resolve()
	{
		const auto& module = REL::Module::get();
		std::unordered_map<std::uint64_t, std::vector<Address*>> wanted;
		std::vector<std::string_view> missing;
		for (auto* address : Address::Declared()) {
			if (const auto id = address->Id(module.version())) {
				wanted[id].push_back(address);
			} else {
				missing.push_back(address->Name());
			}
		}
		// Every ID of the Address Library with its offset: CommonLibSSE's lookup of one ID ends the game if the ID is missing.
		for (const auto& [id, offset] : REL::Offset2ID{}) {
			if (const auto it = wanted.find(id); it != wanted.end()) {
				for (auto* address : it->second) {
					address->_address = module.base() + offset;
				}
				wanted.erase(it);
			}
		}
		for (const auto& [id, addresses] : wanted) {
			for (const auto* address : addresses) {
				missing.push_back(address->Name());
			}
		}
		std::ranges::sort(missing);
		std::string names;
		for (const auto name : missing) {
			names += std::format("{}{}", names.empty() ? "" : ", ", name);
		}
		return names;
	}
}
