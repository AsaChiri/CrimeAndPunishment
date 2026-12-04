// SPDX-License-Identifier: MIT
// Crime and Punishment's C++ API for SKSE plugins. Forms are passed as form IDs, so it works with any CommonLib fork. The interfaces
// are versioned and only grow; no STL types, exceptions or ownership transfer cross the boundary. Calls run on the main thread.
#pragma once

#include <cstdint>

namespace CnP::API
{
	using FormID = std::uint32_t;
	using ID = std::uint32_t;

	// The events of 05 §2, by the same names.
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
	inline constexpr EventMask MaskOf(EventType a_type) { return EventMask{ 1 } << static_cast<std::uint32_t>(a_type); }
	inline constexpr EventMask kAllEvents = 0x1FF;

	struct Event
	{
		EventType type;
		FormID sender;     // the jurisdiction's faction; 0 for none
		const char* text;  // as the text argument of 05 §2; valid during the call
		double number;     // as the number argument
	};

	// Receives the errors of a law change that is refused.
	class IErrorSink
	{
	public:
		virtual void Error(const char* a_text) noexcept = 0;

	protected:
		~IErrorSink() = default;
	};

	class IListener
	{
	public:
		virtual void OnEvent(const Event& a_event) noexcept = 0;

	protected:
		~IListener() = default;
	};

	class IAPI1
	{
	public:
		// Events from then on, those of the mask; the listener stays registered for the session.
		virtual void Listen(IListener* a_listener, EventMask a_mask) noexcept = 0;
		// As the Papyrus functions of the same names.
		virtual void Pardon(FormID a_jurisdiction, const char* a_name) noexcept = 0;
		virtual bool SubmitTo(FormID a_npc) noexcept = 0;
		// True if the change is accepted; otherwise false, the errors go to a_errors (which may be null) and the law stays as it was.
		virtual bool SetLaw(const char* a_path, const char* a_json, IErrorSink* a_errors) noexcept = 0;
		virtual bool PatchLaw(const char* a_path, const char* a_patch, IErrorSink* a_errors) noexcept = 0;
		virtual bool ImportLaw(const char* a_file, bool a_merge, IErrorSink* a_errors) noexcept = 0;

	protected:
		~IAPI1() = default;
	};
}
