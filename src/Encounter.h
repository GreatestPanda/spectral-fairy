#pragma once
// SlowBlink: a Khajiit wizard camped ~50 ft outside the Helgen escape cave.
// He studies the wild fae and teaches the player Spectral Fairy.

namespace RE
{
	class SpellItem;
}

namespace sf::encounter
{
	// Call at kDataLoaded with the Spectral Fairy spell. Registers the event sinks.
	void Init(RE::SpellItem* a_spell);
}
