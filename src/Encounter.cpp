#include "Encounter.h"

#include "Config.h"

#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <chrono>
#include <cmath>
#include <string>
#include <thread>

using namespace std::literals;

namespace sf::encounter
{
	namespace
	{
		constexpr auto kPluginFile = "SpectralFairy.esp"sv;
		constexpr RE::FormID kNpcLocalID = 0x802;     // NPC_ SpectralFairySlowBlink
		constexpr RE::FormID kPlacedLocalID = 0x803;  // GLOB SpectralFairySlowBlinkPlaced
		constexpr float kUnitsPerFoot = 21.33f;       // 70 units per meter

		RE::SpellItem* g_spell{ nullptr };
		RE::TESNPC* g_npc{ nullptr };
		RE::TESGlobal* g_placed{ nullptr };
		bool g_pending{ false };

		constexpr const char* kIntro =
			"SlowBlink looks up from the fire, tail flicking.\n\n"
			"\"Ah. A traveler on the Riverwood road, and smelling of smoke and dragonfire. Sit, sit - the "
			"rabbit is nearly done, and SlowBlink has been talking only to the wind for days.\n\n"
			"This one studies the wild fae of these hills. Tricky spirits, quick as a thought, they dart "
			"and dive and burst like embers when they strike. SlowBlink has learned to bind one with a "
			"far-speaker's rod and see through its eyes.\n\n"
			"The College at Winterhold will not hear a Khajiit who only talks. So SlowBlink makes spells, "
			"and spells must be tested. You look like someone who will meet many enemies. Take this, "
			"walker. Pull the throttle low to wake the fairy. Fly it true. And tell the mages of "
			"Winterhold whose spell it was.\"";

		std::string Lower(std::string s)
		{
			std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return s;
		}

		// "Skyrim.esm|0x0001B1D1" -> form, or nullptr
		RE::TESForm* ParseForm(const std::string& a_spec)
		{
			const auto bar = a_spec.find('|');
			if (bar == std::string::npos)
				return nullptr;
			try {
				const auto id = static_cast<RE::FormID>(std::stoul(a_spec.substr(bar + 1), nullptr, 16)) & 0x00FFFFFF;
				return RE::TESDataHandler::GetSingleton()->LookupForm(id, a_spec.substr(0, bar));
			} catch (...) {
				return nullptr;
			}
		}

		// Finds the first form of type T whose .nif path contains every keyword.
		template <class T>
		RE::TESBoundObject* FindByModel(std::initializer_list<const char*> a_keywords)
		{
			for (auto form : RE::TESDataHandler::GetSingleton()->GetFormArray<T>()) {
				if (!form)
					continue;
				const char* model = form->GetModel();
				if (!model || !*model)
					continue;
				const auto path = Lower(model);
				bool all = true;
				for (auto kw : a_keywords)
					all = all && path.find(kw) != std::string::npos;
				if (all) {
					SKSE::log::info("Using {:08X} ({}) for '{}'", form->GetFormID(), model, *a_keywords.begin());
					return form;
				}
			}
			return nullptr;
		}

		RE::TESBoundObject* ResolveProp(const std::string& a_override, RE::TESBoundObject* (*a_finder)())
		{
			if (!a_override.empty()) {
				if (auto f = ParseForm(a_override); f && f->IsBoundObject())
					return static_cast<RE::TESBoundObject*>(f);
				SKSE::log::warn("Override '{}' not found, searching instead", a_override);
			}
			return a_finder();
		}

		RE::TESObjectARMO* FindArmorByName(const std::string& a_name)
		{
			if (a_name.empty())
				return nullptr;
			for (auto armo : RE::TESDataHandler::GetSingleton()->GetFormArray<RE::TESObjectARMO>()) {
				if (armo && a_name == armo->GetName())
					return armo;
			}
			return nullptr;
		}

		float GroundZ(const RE::NiPoint3& a_at, float a_fallback)
		{
			auto player = RE::PlayerCharacter::GetSingleton();
			auto cell = player ? player->GetParentCell() : nullptr;
			auto world = cell ? cell->GetbhkWorld() : nullptr;
			if (!world)
				return a_fallback;
			const float s = RE::bhkWorld::GetWorldScale();
			RE::bhkPickData pick{};
			pick.rayInput.from = RE::hkVector4(a_at.x * s, a_at.y * s, (a_at.z + 1500.0f) * s, 0.0f);
			pick.rayInput.to = RE::hkVector4(a_at.x * s, a_at.y * s, (a_at.z - 3000.0f) * s, 0.0f);
			pick.rayInput.filterInfo.SetCollisionLayer(RE::COL_LAYER::kLOS);
			world->PickObject(pick);
			if (!pick.rayOutput.HasHit())
				return a_fallback;
			return (a_at.z + 1500.0f) - 4500.0f * pick.rayOutput.hitFraction;
		}

		RE::NiPointer<RE::TESObjectREFR> Place(RE::TESBoundObject* a_base, const RE::NiPoint3& a_pos, float a_heading)
		{
			auto player = RE::PlayerCharacter::GetSingleton();
			if (!a_base || !player)
				return nullptr;
			auto ref = player->PlaceObjectAtMe(a_base, true);
			if (!ref)
				return nullptr;
			ref->data.angle = { 0.0f, 0.0f, a_heading };
			ref->SetPosition(a_pos);
			return ref;
		}

		bool InTriggerLocation(RE::TESObjectCELL* a_cell)
		{
			const auto want = Lower(GetConfig().slowBlinkLocation);
			for (auto loc = a_cell ? a_cell->GetLocation() : nullptr; loc; loc = loc->parentLoc) {
				const char* name = loc->GetName();
				if (name && Lower(name) == want)
					return true;
			}
			return false;
		}

		// "x,y" or "x,y,z" from the INI (get them in game with: player.getpos x / y / z).
		// Returns 0 if not set, 2 or 3 for the number of values read.
		int ParsePoint(const std::string& a_text, RE::NiPoint3& a_out)
		{
			const int n = std::sscanf(a_text.c_str(), "%f , %f , %f", &a_out.x, &a_out.y, &a_out.z);
			return n >= 2 ? n : 0;
		}

		void SetUpCamp()
		{
			const auto& cfg = GetConfig();
			auto player = RE::PlayerCharacter::GetSingleton();
			if (!player || !g_npc || !g_placed || g_placed->value != 0.0f)
				return;
			auto cell = player->GetParentCell();
			if (!cell || !cell->IsExteriorCell())
				return;

			// Default: just ahead of where the player walks into the Riverwood area, off to the side of
			// the road. PlaceAt in the INI pins an exact spot instead.
			const auto origin = player->GetPosition();
			const float playerHeading = player->GetAngleZ();
			const RE::NiPoint3 pfwd{ std::sin(playerHeading), std::cos(playerHeading), 0.0f };
			const RE::NiPoint3 pright{ pfwd.y, -pfwd.x, 0.0f };

			RE::NiPoint3 fire{};
			const int given = ParsePoint(cfg.slowBlinkPlaceAt, fire);
			if (given == 0) {
				fire = origin + pfwd * static_cast<float>(cfg.slowBlinkDistanceFeet * kUnitsPerFoot) +
				       pright * static_cast<float>(cfg.slowBlinkSideFeet * kUnitsPerFoot);
				fire.z = GroundZ(fire, origin.z);
			} else if (given == 2) {
				// Only x,y given: find the ground there. Ray starts high above the player.
				constexpr float kNoHit = -1.0e9f;
				fire.z = origin.z + 1500.0f;
				fire.z = GroundZ(fire, kNoHit);
				if (fire.z == kNoHit) {
					SKSE::log::info("Camp spot not loaded yet; will try again on the next cell");
					return;  // g_placed stays 0, so the next Riverwood cell entry retries
				}
			}

			// "heading" = direction from the camp towards the player; SlowBlink sits facing them.
			RE::NiPoint3 toPlayer = origin - fire;
			toPlayer.z = 0.0f;
			if (toPlayer.Unitize() < 1.0f)
				toPlayer = pfwd * -1.0f;
			const float heading = std::atan2(-toPlayer.x, -toPlayer.y);  // camp "forward" = away from player
			const RE::NiPoint3 fwd{ std::sin(heading), std::cos(heading), 0.0f };

			auto campfire = ResolveProp(cfg.campfireForm, []() {
				auto f = FindByModel<RE::TESObjectSTAT>({ "campfire", "burning" });
				return f ? f : FindByModel<RE::BGSMovableStatic>({ "campfire" });
			});
			auto spit = ResolveProp(cfg.cookingSpitForm, []() { return FindByModel<RE::TESFurniture>({ "cookingspit" }); });

			Place(campfire, fire, 0.0f);
			auto spitRef = Place(spit, fire, heading);

			// SlowBlink sits on the far side of the fire, facing the road so he sees who comes along.
			RE::NiPoint3 seat = fire + fwd * 90.0f;
			seat.z = GroundZ(seat, fire.z);
			const float faceCave = heading + 3.14159265f;
			auto npcRef = Place(g_npc, seat, faceCave);
			if (!npcRef) {
				SKSE::log::error("Could not place SlowBlink");
				return;
			}
			g_placed->value = 1.0f;
			SKSE::log::info("SlowBlink's camp set at ({:.0f}, {:.0f}, {:.0f})", fire.x, fire.y, fire.z);

			auto actor = npcRef->As<RE::Actor>();
			if (actor) {
				if (auto robe = FindArmorByName(cfg.slowBlinkRobe)) {
					actor->AddObjectToContainer(robe, nullptr, 1, nullptr);
					RE::ActorEquipManager::GetSingleton()->EquipObject(actor, robe);
				}
			}

			// Give the AI a moment to come up, then send him to cook at the spit.
			if (spitRef && actor) {
				const auto spitHandle = spitRef->GetHandle();
				const auto npcHandle = npcRef->GetHandle();
				std::thread([spitHandle, npcHandle]() {
					std::this_thread::sleep_for(3s);
					SKSE::GetTaskInterface()->AddTask([spitHandle, npcHandle]() {
						auto s = spitHandle.get();
						auto n = npcHandle.get();
						if (s && n)
							s->ActivateRef(n.get(), 0, nullptr, 1, false);
					});
				}).detach();
			}
		}

		class CellSink : public RE::BSTEventSink<RE::BGSActorCellEvent>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(const RE::BGSActorCellEvent* a_event,
				RE::BSTEventSource<RE::BGSActorCellEvent>*) override
			{
				if (!a_event || a_event->flags != RE::BGSActorCellEvent::CellFlag::kEnter)
					return RE::BSEventNotifyControl::kContinue;
				auto cell = RE::TESForm::LookupByID<RE::TESObjectCELL>(a_event->cellID);
				if (!cell)
					return RE::BSEventNotifyControl::kContinue;

				if (!g_pending && cell->IsExteriorCell() && GetConfig().slowBlinkEnabled && g_placed &&
					g_placed->value == 0.0f && InTriggerLocation(cell)) {
					g_pending = true;
					std::thread([]() {
						std::this_thread::sleep_for(1500ms);
						SKSE::GetTaskInterface()->AddTask([]() {
							SetUpCamp();
							g_pending = false;
						});
					}).detach();
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};

		class ActivateSink : public RE::BSTEventSink<RE::TESActivateEvent>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(const RE::TESActivateEvent* a_event,
				RE::BSTEventSource<RE::TESActivateEvent>*) override
			{
				auto player = RE::PlayerCharacter::GetSingleton();
				if (!a_event || !a_event->objectActivated || a_event->actionRef.get() != player || !g_spell)
					return RE::BSEventNotifyControl::kContinue;
				if (a_event->objectActivated->GetBaseObject() != g_npc || player->HasSpell(g_spell))
					return RE::BSEventNotifyControl::kContinue;

				SKSE::GetTaskInterface()->AddTask([]() {
					auto p = RE::PlayerCharacter::GetSingleton();
					if (!p || p->HasSpell(g_spell))
						return;
					RE::DebugMessageBox(kIntro);
					p->AddSpell(g_spell);
					RE::SendHUDMessage::ShowHUDMessage("Spell learned: Spectral Fairy");
				});
				return RE::BSEventNotifyControl::kContinue;
			}
		};
	}

	void Init(RE::SpellItem* a_spell)
	{
		g_spell = a_spell;
		auto dh = RE::TESDataHandler::GetSingleton();
		g_npc = dh->LookupForm<RE::TESNPC>(kNpcLocalID, kPluginFile);
		g_placed = dh->LookupForm<RE::TESGlobal>(kPlacedLocalID, kPluginFile);
		if (!g_npc || !g_placed) {
			SKSE::log::error("SlowBlink records missing from {}", kPluginFile);
			return;
		}

		static CellSink cellSink;
		static ActivateSink activateSink;
		if (auto player = RE::PlayerCharacter::GetSingleton())
			player->AsBGSActorCellEventSource()->AddEventSink(&cellSink);
		RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESActivateEvent>(&activateSink);
		SKSE::log::info("SlowBlink waits outside {}", GetConfig().slowBlinkLocation);
	}
}
