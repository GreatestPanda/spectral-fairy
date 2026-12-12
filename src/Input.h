#pragma once
// Radio / gamepad input. Std-only header; implementation uses winmm + XInput.
//
// An ELRS / EdgeTX radio in "USB Joystick (HID)" mode, or an ELRS TX module in
// "BLE Joystick" mode, shows up as a normal HID joystick. Under Proton on the
// Steam Deck it is exposed to the game through Wine's winmm/DirectInput layer.

#include <cstdint>
#include <string>
#include <vector>

namespace sf::input
{
	struct RawState
	{
		bool connected{ false };
		bool isGamepad{ false };       // XInput fallback (Steam Deck sticks / Xbox pad)
		double axes[6]{};              // normalised to [-1, 1]
		std::uint32_t buttons{ 0 };    // bit N = button N
		std::string deviceName;
	};

	struct Selector
	{
		std::string nameContains;      // comma separated, case-insensitive
		int index{ -1 };
		bool allowGamepad{ true };
	};

	// Lists all joysticks winmm can see, as "id: name (axes, buttons)".
	std::vector<std::string> ListJoysticks();

	// Polls the selected device. Rescans periodically if nothing is connected.
	bool Poll(const Selector& sel, RawState& out);
}
