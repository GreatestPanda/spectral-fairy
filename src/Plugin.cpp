// Spectral Fairy - SKSE plugin entry point.
#include "Config.h"
#include "Drone.h"
#include "Encounter.h"
#include "Input.h"

#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>
#include <spdlog/sinks/basic_file_sink.h>

#include <string>

using namespace std::literals;

namespace
{
	constexpr auto kPluginFile = "SpectralFairy.esp"sv;
	constexpr RE::FormID kSpellLocalID = 0x801;  // SPEL SpectralFairySpell (see tools/make_esp.py)

	RE::SpellItem* g_spell{ nullptr };

	void SetupLog()
	{
		auto dir = SKSE::log::log_directory();
		if (!dir)
			return;
		auto path = *dir / "SpectralFairy.log";
		auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path.string(), true);
		auto log = std::make_shared<spdlog::logger>("global", std::move(sink));
		log->set_level(spdlog::level::info);
		log->flush_on(spdlog::level::info);
		spdlog::set_default_logger(std::move(log));
		spdlog::set_pattern("[%H:%M:%S.%e] [%l] %v");
	}

	// "Skyrim.esm|0x01C789" -> SpellItem*
	RE::SpellItem* ParseSpell(const std::string& a_spec)
	{
		const auto bar = a_spec.find('|');
		if (bar == std::string::npos)
			return nullptr;
		const auto mod = a_spec.substr(0, bar);
		const auto id = static_cast<RE::FormID>(std::stoul(a_spec.substr(bar + 1), nullptr, 16)) & 0x00FFFFFF;
		auto dh = RE::TESDataHandler::GetSingleton();
		return dh ? dh->LookupForm<RE::SpellItem>(id, mod) : nullptr;
	}

	class SpellCastSink : public RE::BSTEventSink<RE::TESSpellCastEvent>
	{
	public:
		static SpellCastSink* Get()
		{
			static SpellCastSink sink;
			return &sink;
		}

		RE::BSEventNotifyControl ProcessEvent(const RE::TESSpellCastEvent* a_event,
			RE::BSTEventSource<RE::TESSpellCastEvent>*) override
		{
			if (a_event && g_spell && a_event->spell == g_spell->GetFormID() && a_event->object &&
				a_event->object.get() == RE::PlayerCharacter::GetSingleton()) {
				SKSE::log::info("Spectral Fairy cast by player");
				sf::drone::RequestLaunch();
			}
			return RE::BSEventNotifyControl::kContinue;
		}
	};

	void GiveSpell()
	{
		if (!g_spell || !sf::GetConfig().giveSpellOnLoad)
			return;
		auto player = RE::PlayerCharacter::GetSingleton();
		if (player && !player->HasSpell(g_spell)) {
			player->AddSpell(g_spell);
			SKSE::log::info("Added Spectral Fairy spell to player");
		}
	}

	void OnMessage(SKSE::MessagingInterface::Message* a_msg)
	{
		switch (a_msg->type) {
		case SKSE::MessagingInterface::kDataLoaded:
			{
				auto dh = RE::TESDataHandler::GetSingleton();
				g_spell = dh ? dh->LookupForm<RE::SpellItem>(kSpellLocalID, kPluginFile) : nullptr;
				if (!g_spell) {
					SKSE::log::error("{} not loaded or spell missing - is the plugin enabled?", kPluginFile);
					return;
				}

				const auto& payload = sf::GetConfig().payloadSpell;
				auto payloadSpell = ParseSpell(payload);
				if (!payloadSpell)
					SKSE::log::error("PayloadSpell '{}' not found - impacts will not explode", payload);
				sf::drone::SetPayload(payloadSpell);
				auto iceSpell = ParseSpell(sf::GetConfig().iceSpell);
				if (!iceSpell)
					SKSE::log::error("IceSpell '{}' not found - the fairy cannot shoot", sf::GetConfig().iceSpell);
				sf::drone::SetIceSpell(iceSpell);

				sf::drone::InstallHooks();
				if (sf::GetConfig().slowBlinkEnabled)
					sf::encounter::Init(g_spell);
				else
					SKSE::log::info("SlowBlink disabled; spell is given on load");
				RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESSpellCastEvent>(SpellCastSink::Get());
				SKSE::log::info("Spectral Fairy ready");
				break;
			}
		case SKSE::MessagingInterface::kPreLoadGame:
			SKSE::log::info("Save is loading...");
			break;
		case SKSE::MessagingInterface::kPostLoadGame:
		case SKSE::MessagingInterface::kNewGame:
			SKSE::log::info("Game loaded (type {}), giving spell if needed", a_msg->type);
			GiveSpell();
			SKSE::log::info("Load handling done");
			break;
		default:
			break;
		}
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse);
	SetupLog();
	sf::LoadConfig("Data/SKSE/Plugins/SpectralFairy.ini");
	SKSE::log::info("Spectral Fairy loading");
	SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
	return true;
}
