// SPDX-License-Identifier: GPL-3.0-or-later
#include "CnP.h"

#include <GameTest/GameTest.h>

#include <catch2/reporters/catch_reporter_event_listener.hpp>
#include <catch2/reporters/catch_reporter_registrars.hpp>

#include <map>

using namespace GameTest;

namespace cnp_game_tests
{
	namespace
	{
		class Listener : public CnP::API::IListener
		{
		public:
			void OnEvent(const CnP::API::Event& a_event) noexcept override
			{
				const std::lock_guard lock(_lock);
				_events.push_back({ a_event.type, a_event.sender, a_event.text ? a_event.text : "", a_event.number });
			}

			std::size_t Size() const
			{
				const std::lock_guard lock(_lock);
				return _events.size();
			}

			std::vector<Recorded> Since(std::size_t a_from, CnP::API::EventType a_type, std::string_view a_text) const
			{
				const std::lock_guard lock(_lock);
				std::vector<Recorded> found;
				for (std::size_t i = a_from; i < _events.size(); ++i) {
					if (_events[i].type == a_type && (a_text.empty() || _events[i].text == a_text)) {
						found.push_back(_events[i]);
					}
				}
				return found;
			}

		private:
			mutable std::mutex _lock;
			std::vector<Recorded> _events;
		};

		class ModEventCounter : public RE::BSTEventSink<SKSE::ModCallbackEvent>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent* a_event, RE::BSTEventSource<SKSE::ModCallbackEvent>*) override
			{
				if (a_event) {
					const char* name = a_event->eventName.c_str();
					const std::lock_guard lock(_lock);
					++_counts[name ? name : ""];
				}
				return RE::BSEventNotifyControl::kContinue;
			}

			std::size_t Count(std::string_view a_name) const
			{
				const std::lock_guard lock(_lock);
				const auto it = _counts.find(a_name);
				return it == _counts.end() ? 0 : it->second;
			}

		private:
			mutable std::mutex _lock;
			std::map<std::string, std::size_t, std::less<>> _counts;
		};

		CnP::API::IAPI1* api = nullptr;
		Listener listener;
		ModEventCounter modEvents;

		class StartListening : public Catch::EventListenerBase
		{
		public:
			using EventListenerBase::EventListenerBase;

			void testRunStarting(const Catch::TestRunInfo&) override
			{
				try {
					OnMain([] {
						api = CnP::API::Request();
						if (api) {
							api->Listen(&listener, CnP::API::kAllEvents);
						}
						if (auto* source = SKSE::GetModCallbackEventSource()) {
							source->AddEventSink(&modEvents);
						}
						return true;
					});
				} catch (const std::exception& e) {
					logger::error("not listening to CnP's events: {}", e.what());
				}
			}
		};
	}

	CnP::API::IAPI1& Api()
	{
		if (!api) {
			throw Failure("CnP's API isn't there");
		}
		return *api;
	}

	std::size_t EventMark() { return listener.Size(); }

	std::vector<Recorded> EventsSince(std::size_t a_mark, CnP::API::EventType a_type, std::string_view a_text)
	{
		return listener.Since(a_mark, a_type, a_text);
	}

	std::size_t ModEventCount(std::string_view a_name) { return modEvents.Count(a_name); }

	void ImportLaw(const std::string& a_file)
	{
		INFO("the law " << a_file);
		auto* cnp = &Api();
		const auto errors = std::make_shared<ErrorText>();
		const auto mark = EventMark();
		const bool lawImported = OnMain([cnp, a_file, errors] { return cnp->ImportLaw(a_file.c_str(), false, errors.get()); });
		UNSCOPED_INFO(errors->text);
		CHECK(lawImported);
		const bool lawChangedEventFollows = WaitFor([mark] { return !EventsSince(mark, CnP::API::EventType::kLawChanged).empty(); }, 5s);
		CHECK(lawChangedEventFollows);
	}
}

CATCH_REGISTER_LISTENER(cnp_game_tests::StartListening)
