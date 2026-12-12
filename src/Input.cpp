#include "Input.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <mmsystem.h>
#include <Xinput.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <sstream>

namespace sf::input
{
	namespace
	{
		struct Selected
		{
			int id{ -1 };
			JOYCAPSA caps{};
			std::chrono::steady_clock::time_point lastScan{};
		} g_sel;

		std::string Lower(std::string s)
		{
			std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return s;
		}

		bool NameMatches(const std::string& name, const std::string& list)
		{
			if (list.empty())
				return true;
			const auto lname = Lower(name);
			std::stringstream ss(list);
			std::string token;
			while (std::getline(ss, token, ',')) {
				token.erase(0, token.find_first_not_of(' '));
				token.erase(token.find_last_not_of(' ') + 1);
				if (!token.empty() && lname.find(Lower(token)) != std::string::npos)
					return true;
			}
			return false;
		}

		double Norm(DWORD v, UINT lo, UINT hi)
		{
			if (hi <= lo)
				return 0.0;
			const double t = (static_cast<double>(v) - lo) / (static_cast<double>(hi) - lo);
			return std::clamp(t * 2.0 - 1.0, -1.0, 1.0);
		}

		int FindJoystick(const Selector& sel, JOYCAPSA& capsOut)
		{
			const UINT n = joyGetNumDevs();
			int fallback = -1;
			for (UINT id = 0; id < n && id < 16; ++id) {
				JOYINFOEX info{ sizeof(JOYINFOEX), JOY_RETURNALL };
				if (joyGetPosEx(id, &info) != JOYERR_NOERROR)
					continue;  // not plugged in
				JOYCAPSA caps{};
				if (joyGetDevCapsA(id, &caps, sizeof(caps)) != JOYERR_NOERROR)
					continue;
				if (sel.index >= 0) {
					if (static_cast<int>(id) == sel.index) {
						capsOut = caps;
						return static_cast<int>(id);
					}
					continue;
				}
				if (NameMatches(caps.szPname, sel.nameContains)) {
					capsOut = caps;
					return static_cast<int>(id);
				}
				// Remember the first device with >= 4 axes as a last resort
				if (fallback < 0 && caps.wNumAxes >= 4) {
					fallback = static_cast<int>(id);
					capsOut = caps;
				}
			}
			return fallback;
		}

		bool PollGamepad(RawState& out)
		{
			for (DWORD i = 0; i < XUSER_MAX_COUNT; ++i) {
				XINPUT_STATE st{};
				if (XInputGetState(i, &st) != ERROR_SUCCESS)
					continue;
				const auto& g = st.Gamepad;
				auto s = [](SHORT v) { return std::clamp(v / 32767.0, -1.0, 1.0); };
				// Mapped like a radio in "Mode 2": X=roll(RX) Y=pitch(RY) Z=throttle(LY) R=yaw(LX)
				out.axes[0] = s(g.sThumbRX);
				out.axes[1] = -s(g.sThumbRY);  // radio convention: stick forward = negative
				out.axes[2] = s(g.sThumbLY);
				out.axes[3] = s(g.sThumbLX);
				out.axes[4] = g.bRightTrigger / 127.5 - 1.0;
				out.axes[5] = g.bLeftTrigger / 127.5 - 1.0;
				out.buttons = g.wButtons;
				out.connected = true;
				out.isGamepad = true;
				out.deviceName = "XInput gamepad " + std::to_string(i);
				return true;
			}
			return false;
		}
	}

	std::vector<std::string> ListJoysticks()
	{
		std::vector<std::string> list;
		const UINT n = joyGetNumDevs();
		for (UINT id = 0; id < n && id < 16; ++id) {
			JOYINFOEX info{ sizeof(JOYINFOEX), JOY_RETURNALL };
			if (joyGetPosEx(id, &info) != JOYERR_NOERROR)
				continue;
			JOYCAPSA caps{};
			if (joyGetDevCapsA(id, &caps, sizeof(caps)) != JOYERR_NOERROR)
				continue;
			list.push_back(std::to_string(id) + ": " + caps.szPname + " (" + std::to_string(caps.wNumAxes) +
						   " axes, " + std::to_string(caps.wNumButtons) + " buttons)");
		}
		return list;
	}

	bool Poll(const Selector& sel, RawState& out)
	{
		out = {};
		const auto now = std::chrono::steady_clock::now();

		if (g_sel.id < 0 && now - g_sel.lastScan > std::chrono::seconds(2)) {
			g_sel.lastScan = now;
			g_sel.id = FindJoystick(sel, g_sel.caps);
		}

		if (g_sel.id >= 0) {
			JOYINFOEX info{ sizeof(JOYINFOEX), JOY_RETURNALL };
			if (joyGetPosEx(static_cast<UINT>(g_sel.id), &info) == JOYERR_NOERROR) {
				const auto& c = g_sel.caps;
				out.axes[0] = Norm(info.dwXpos, c.wXmin, c.wXmax);
				out.axes[1] = Norm(info.dwYpos, c.wYmin, c.wYmax);
				out.axes[2] = Norm(info.dwZpos, c.wZmin, c.wZmax);
				out.axes[3] = Norm(info.dwRpos, c.wRmin, c.wRmax);
				out.axes[4] = Norm(info.dwUpos, c.wUmin, c.wUmax);
				out.axes[5] = Norm(info.dwVpos, c.wVmin, c.wVmax);
				out.buttons = info.dwButtons;
				out.connected = true;
				out.deviceName = c.szPname;
				return true;
			}
			g_sel.id = -1;  // unplugged / BT dropped; rescan later
		}

		if (sel.allowGamepad)
			return PollGamepad(out);
		return false;
	}
}
