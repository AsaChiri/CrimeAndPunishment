// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "CnP/API.h"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace cnp::ui
{
	// What a call of the API writes, with standard types: CnP's menu and its Papyrus functions read the API with these.
	class Scratch final : public CnP::API::IScratch
	{
	public:
		char* Allocate(std::size_t a_size) noexcept override
		{
			_buffer = std::make_unique_for_overwrite<char[]>(a_size);
			return _buffer.get();
		}

	private:
		std::unique_ptr<char[]> _buffer;
	};

	class Strings final : public CnP::API::IStringSink
	{
	public:
		void Add(const char* a_text) noexcept override { texts.emplace_back(a_text ? a_text : ""); }

		std::vector<std::string> texts;
	};

	class Ids final : public CnP::API::IIdSink
	{
	public:
		void Add(CnP::API::ID a_id) noexcept override { ids.push_back(a_id); }

		std::vector<CnP::API::ID> ids;
	};

	class Errors final : public CnP::API::IErrorSink
	{
	public:
		void Error(const char* a_text) noexcept override
		{
			if (!text.empty()) {
				text += '\n';
			}
			text += a_text ? a_text : "";
		}

		std::string text;
	};

	// The text a call writes in a_call(scratch).
	template <class F>
	std::string TextOf(F&& a_call)
	{
		Scratch scratch;
		return std::forward<F>(a_call)(scratch);
	}

	// The names or IDs a call lists in a_call(sink).
	template <class F>
	std::vector<std::string> NamesOf(F&& a_call)
	{
		Strings names;
		std::forward<F>(a_call)(names);
		return std::move(names.texts);
	}

	template <class F>
	std::vector<CnP::API::ID> IdsOf(F&& a_call)
	{
		Ids ids;
		std::forward<F>(a_call)(ids);
		return std::move(ids.ids);
	}

	// "" when the change a_call(errors) makes is accepted, otherwise its errors.
	template <class F>
	std::string OutcomeOf(F&& a_call)
	{
		Errors errors;
		if (std::forward<F>(a_call)(&errors)) {
			return {};
		}
		return errors.text.empty() ? std::string("refused") : std::move(errors.text);
	}

	// CnP's public API with standard types, as CnP's menu uses it (02 §3). Main thread only, as the API is.
	class Client
	{
	public:
		explicit Client(CnP::API::IAPI1& a_api) :
			_api(a_api)
		{}

		CnP::API::IAPI1& Api() const { return _api; }

		std::string GetLaw(std::string_view a_path) const;  // "" if there is nothing
		std::vector<std::string> ListLaw(std::string_view a_path) const;
		// "" when the change is accepted, otherwise the error.
		std::string SetLaw(std::string_view a_path, std::string_view a_json) const;
		std::string PatchLaw(std::string_view a_path, std::string_view a_patch) const;
		std::string ImportLaw(std::string_view a_file, bool a_merge) const;
		std::string ExportLaw(std::string_view a_file) const;
		std::string GetDefinition(std::string_view a_path) const;
		std::vector<std::string> ListDefinitions(std::string_view a_path) const;
		std::vector<std::string> ListLawFiles() const;
		std::vector<std::string> ListErrors() const;
		std::vector<CnP::API::ID> GetIncidents(CnP::API::FormID a_jurisdiction, std::string_view a_name = {}) const;
		std::vector<CnP::API::ID> GetCharges(CnP::API::FormID a_jurisdiction, std::string_view a_name = {}) const;
		std::string GetRunningEncounter() const;  // "" if none
		std::string GetCustody() const;           // the presenter; "" if the player isn't in custody

	private:
		CnP::API::IAPI1& _api;
	};
}
