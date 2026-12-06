// SPDX-License-Identifier: MIT
// Crime and Punishment's C++ API for SKSE plugins. Forms are form IDs, so it works with any CommonLib fork. The interfaces are versioned
// and only grow; no STL types, exceptions or ownership cross the boundary. Call Request() at kPostLoad or later.
#pragma once

#include <cstddef>
#include <cstdint>

struct HINSTANCE__;  // <Windows.h>'s module handle

namespace CnP::API
{
	using FormID = std::uint32_t;
	using ID = std::uint32_t;

	// An int, float, bool (1 or 0) or form ID is a number; a string is text.
	struct Field
	{
		const char* name;
		double number;
		const char* text;  // nullptr for a number
	};

	struct IncidentDesc
	{
		const char* crime;
		FormID victim;
		FormID jurisdiction;  // 0: the victim's crime faction
		const Field* fields;  // those the crime doesn't declare are ignored; the others take the declared type
		std::uint32_t fieldCount;
	};

	// The Papyrus events of the same names.
	enum class EventType : std::uint32_t
	{
		kIncidentRecorded,
		kEnforcementChanged,
		kEncounterBegan,
		kEncounterEnded,
		kResponseChosen,
		kSentenceAccepted,
		kPunishmentEnded,
		kSentenceDone,
		kLawChanged
	};

	using EventMask = std::uint32_t;  // bit 1 << EventType for each event wanted
	constexpr EventMask MaskOf(EventType a_type) { return EventMask{ 1 } << static_cast<std::uint32_t>(a_type); }
	inline constexpr EventMask kAllEvents = 0x1FF;

	struct Event
	{
		EventType type;
		FormID sender;     // the jurisdiction's faction; 0 for none
		const char* text;  // as the text argument in Papyrus; valid during the call
		double number;     // as the number argument
	};

	class IArgs
	{
	public:
		virtual std::uint32_t Count() const noexcept = 0;
		virtual double Get(std::uint32_t a_index) const noexcept = 0;  // 0 past the end

	protected:
		~IArgs() = default;
	};

	// What the expression that calls the function reads; 0 for what its place doesn't have.
	class IExprContext
	{
	public:
		virtual FormID Jurisdiction() const noexcept = 0;  // the jurisdiction's faction
		virtual FormID Offender() const noexcept = 0;
		virtual FormID Victim() const noexcept = 0;
		virtual FormID Enforcer() const noexcept = 0;
		virtual ID Incident() const noexcept = 0;  // the incident or charge looked at

	protected:
		~IExprContext() = default;
	};

	// Called by the law's expressions: quick, and changes nothing.
	class IFunction
	{
	public:
		virtual double Call(const IArgs& a_args, const IExprContext& a_context) const noexcept = 0;

	protected:
		~IFunction() = default;
	};

	class IListener
	{
	public:
		virtual void OnEvent(const Event& a_event) noexcept = 0;

	protected:
		~IListener() = default;
	};

	class IErrorSink
	{
	public:
		virtual void Error(const char* a_text) noexcept = 0;

	protected:
		~IErrorSink() = default;
	};

	// The caller's memory for text CnP returns: a buffer of a_size bytes that stays valid until the caller frees it.
	class IScratch
	{
	public:
		virtual char* Allocate(std::size_t a_size) noexcept = 0;

	protected:
		~IScratch() = default;
	};

	class IStringSink
	{
	public:
		virtual void Add(const char* a_text) noexcept = 0;

	protected:
		~IStringSink() = default;
	};

	class IAPI1
	{
	public:
		// For the law's expressions: "arson.damage". False if the name is taken or has no namespace of its own.
		virtual bool RegisterFunction(const char* a_name, IFunction* a_function) noexcept = 0;
		// The listener stays registered for the session.
		virtual void Listen(IListener* a_listener, EventMask a_mask) noexcept = 0;

		// Any thread, queued in order with reports. Report returns the incident's ID, or 0 if the crime isn't installed.
		virtual ID Report(const IncidentDesc& a_incident) noexcept = 0;
		virtual void PardonIncident(ID a_incident) noexcept = 0;

		// From here on: main thread only, as the Papyrus functions of the same names.
		virtual void Pardon(FormID a_jurisdiction, const char* a_name) noexcept = 0;  // a crime, tag or statute; "" = all
		virtual void ClearPunishmentsDue(FormID a_jurisdiction, const char* a_punishment) noexcept = 0;
		virtual bool SubmitTo(FormID a_npc) noexcept = 0;

		// Paths are JSON Pointers; files are Laws/<file>.json. A change returns false when it is refused: the law stays as it was, and the
		// errors go to a_errors, which may be null.
		virtual const char* GetLaw(const char* a_path, IScratch& a_scratch) const noexcept = 0;  // "" if there is nothing
		virtual void ListLaw(const char* a_path, IStringSink& a_names) const noexcept = 0;
		virtual bool SetLaw(const char* a_path, const char* a_json, IErrorSink* a_errors) noexcept = 0;
		virtual bool PatchLaw(const char* a_path, const char* a_patch, IErrorSink* a_errors) noexcept = 0;
		virtual bool ImportLaw(const char* a_file, bool a_merge, IErrorSink* a_errors) noexcept = 0;
		virtual bool ExportLaw(const char* a_file, IErrorSink* a_errors) const noexcept = 0;
		// The installed definitions, by path, such as "/encounters/guards:arrest/responses".
		virtual const char* GetDefinition(const char* a_path, IScratch& a_scratch) const noexcept = 0;
		virtual void ListDefinitions(const char* a_path, IStringSink& a_names) const noexcept = 0;

	protected:
		~IAPI1() = default;
	};

	namespace detail
	{
		// The two kernel32 functions, declared as <Windows.h> declares them, so that both can be included.
		extern "C" __declspec(dllimport) ::HINSTANCE__* __stdcall GetModuleHandleW(const wchar_t* a_name);
		extern "C" __declspec(dllimport) long long(__stdcall* __stdcall GetProcAddress(::HINSTANCE__* a_module, const char* a_name))();
	}

	inline constexpr std::uint32_t kVersion = 1;

	// nullptr when CnP isn't installed.
	inline IAPI1* Request() noexcept
	{
		auto* const module = detail::GetModuleHandleW(L"CrimeAndPunishment.dll");
		const auto request = module ? detail::GetProcAddress(module, "CnP_RequestAPI") : nullptr;
		return request ? static_cast<IAPI1*>(reinterpret_cast<void* (*)(std::uint32_t)>(request)(kVersion)) : nullptr;
	}
}
