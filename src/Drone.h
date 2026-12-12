#pragma once

namespace RE
{
	class SpellItem;
}

namespace sf::drone
{
	// Hooks the free-camera state so the drone can drive the camera (with full roll).
	void InstallHooks();
	// Spell that is cast at the impact point (default: vanilla Fireball).
	void SetPayload(RE::SpellItem* a_spell);
	// Spell the fairy fires while the fire switch is on (default: vanilla Ice Spike).
	void SetIceSpell(RE::SpellItem* a_spell);
	// Queues a launch on the main thread (safe to call from event sinks).
	void RequestLaunch();
	bool IsActive();
}
