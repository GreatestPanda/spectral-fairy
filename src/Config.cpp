#include "Config.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace sf
{
	Config& GetConfig()
	{
		static Config cfg;
		return cfg;
	}

	namespace
	{
		std::string ReadStr(const std::string& ini, const char* sec, const char* key, const std::string& def)
		{
			char buf[512]{};
			GetPrivateProfileStringA(sec, key, def.c_str(), buf, sizeof(buf), ini.c_str());
			std::string s(buf);
			// strip trailing ; comments and whitespace
			if (auto pos = s.find(';'); pos != std::string::npos)
				s.erase(pos);
			while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))
				s.pop_back();
			return s;
		}

		double ReadF(const std::string& ini, const char* sec, const char* key, double def)
		{
			const auto s = ReadStr(ini, sec, key, "");
			return s.empty() ? def : std::strtod(s.c_str(), nullptr);
		}

		int ReadI(const std::string& ini, const char* sec, const char* key, int def)
		{
			const auto s = ReadStr(ini, sec, key, "");
			return s.empty() ? def : std::atoi(s.c_str());
		}

		bool ReadB(const std::string& ini, const char* sec, const char* key, bool def)
		{
			auto s = ReadStr(ini, sec, key, "");
			if (s.empty())
				return def;
			std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return s == "1" || s == "true" || s == "yes" || s == "on";
		}

		AxisMap ReadAxis(const std::string& ini, const char* name, AxisMap def)
		{
			const std::string k = name;
			def.index = ReadI(ini, "Input", (k + "Axis").c_str(), def.index);
			def.invert = ReadB(ini, "Input", (k + "Invert").c_str(), def.invert);
			def.deadband = ReadF(ini, "Input", (k + "Deadband").c_str(), def.deadband);
			return def;
		}

		// Formats: "none", "button:3", "axis:4", "axis:4:low"
		SwitchSource ReadSwitch(const std::string& ini, const char* key)
		{
			SwitchSource s{};
			auto v = ReadStr(ini, "Input", key, "none");
			std::transform(v.begin(), v.end(), v.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			if (v.rfind("button:", 0) == 0) {
				s.kind = SwitchSource::Kind::kButton;
				s.index = std::atoi(v.c_str() + 7);
			} else if (v.rfind("axis:", 0) == 0) {
				s.kind = SwitchSource::Kind::kAxis;
				s.index = std::atoi(v.c_str() + 5);
				s.invert = v.find(":low") != std::string::npos;
			}
			return s;
		}

		Rates ReadRates(const std::string& ini, const char* axis, Rates def)
		{
			const std::string a = axis;
			def.rcRate = ReadF(ini, "Rates", (a + "RcRate").c_str(), def.rcRate);
			def.superRate = ReadF(ini, "Rates", (a + "SuperRate").c_str(), def.superRate);
			def.expo = ReadF(ini, "Rates", (a + "Expo").c_str(), def.expo);
			return def;
		}
	}

	void LoadConfig(const std::string& ini)
	{
		auto& c = GetConfig();

		c.joystickName = ReadStr(ini, "Input", "JoystickName", c.joystickName);
		c.joystickIndex = ReadI(ini, "Input", "JoystickIndex", c.joystickIndex);
		c.allowGamepadFallback = ReadB(ini, "Input", "AllowGamepadFallback", c.allowGamepadFallback);
		c.debugInput = ReadB(ini, "Input", "DebugInput", c.debugInput);
		c.roll = ReadAxis(ini, "Roll", c.roll);
		c.pitch = ReadAxis(ini, "Pitch", c.pitch);
		c.throttle = ReadAxis(ini, "Throttle", c.throttle);
		c.yaw = ReadAxis(ini, "Yaw", c.yaw);
		c.arm = ReadSwitch(ini, "ArmSwitch");
		c.detonate = ReadSwitch(ini, "DetonateSwitch");
		c.abort = ReadSwitch(ini, "AbortSwitch");
		c.fire = ReadSwitch(ini, "FireSwitch");

		auto& f = c.flight;
		f.roll = ReadRates(ini, "Roll", f.roll);
		f.pitch = ReadRates(ini, "Pitch", f.pitch);
		f.yaw = ReadRates(ini, "Yaw", f.yaw);
		f.massKg = ReadF(ini, "Quad", "MassKg", f.massKg);
		f.maxThrustN = ReadF(ini, "Quad", "MaxThrustN", f.maxThrustN);
		f.motorTau = ReadF(ini, "Quad", "MotorResponse", f.motorTau);
		f.rateTau = ReadF(ini, "Quad", "RateResponse", f.rateTau);
		f.gravity = ReadF(ini, "Quad", "Gravity", f.gravity);
		f.dragQuad.x = ReadF(ini, "Quad", "DragSide", f.dragQuad.x);
		f.dragQuad.y = ReadF(ini, "Quad", "DragForward", f.dragQuad.y);
		f.dragQuad.z = ReadF(ini, "Quad", "DragVertical", f.dragQuad.z);
		f.dragLinear = ReadF(ini, "Quad", "DragLinear", f.dragLinear);
		f.throttleMid = ReadF(ini, "Quad", "ThrottleMid", f.throttleMid);
		f.throttleExpo = ReadF(ini, "Quad", "ThrottleExpo", f.throttleExpo);
		f.idleThrottle = ReadF(ini, "Quad", "IdleThrottle", f.idleThrottle);
		f.cameraUptiltDeg = ReadF(ini, "Quad", "CameraUptiltDeg", f.cameraUptiltDeg);

		c.maxFlightSeconds = ReadF(ini, "Spell", "MaxFlightSeconds", c.maxFlightSeconds);
		c.maxRangeMeters = ReadF(ini, "Spell", "MaxRangeMeters", c.maxRangeMeters);
		c.collisionGraceSeconds = ReadF(ini, "Spell", "CollisionGraceSeconds", c.collisionGraceSeconds);
		c.launchHeightMeters = ReadF(ini, "Spell", "LaunchHeightMeters", c.launchHeightMeters);
		c.launchForwardMeters = ReadF(ini, "Spell", "LaunchForwardMeters", c.launchForwardMeters);
		c.payloadSpell = ReadStr(ini, "Spell", "PayloadSpell", c.payloadSpell);
		c.explosionDamage = ReadF(ini, "Spell", "ExplosionDamage", c.explosionDamage);
		c.iceSpell = ReadStr(ini, "Spell", "IceSpell", c.iceSpell);
		c.fireRate = ReadF(ini, "Spell", "FireRate", c.fireRate);
		c.physicalFairy = ReadB(ini, "Fairy", "Physical", c.physicalFairy);
		c.fairyHealth = ReadF(ini, "Fairy", "Health", c.fairyHealth);
		c.fairyScale = ReadF(ini, "Fairy", "Scale", c.fairyScale);
		c.fairyGraceSeconds = ReadF(ini, "Fairy", "GraceSeconds", c.fairyGraceSeconds);
		c.fairyBody = ReadStr(ini, "Fairy", "Body", c.fairyBody);
		c.giveSpellOnLoad = ReadB(ini, "Spell", "GiveSpellOnLoad", c.giveSpellOnLoad);

		c.slowBlinkEnabled = ReadB(ini, "SlowBlink", "Enabled", c.slowBlinkEnabled);
		c.slowBlinkLocation = ReadStr(ini, "SlowBlink", "Location", c.slowBlinkLocation);
		c.slowBlinkPlaceAt = ReadStr(ini, "SlowBlink", "PlaceAt", c.slowBlinkPlaceAt);
		c.slowBlinkDistanceFeet = ReadF(ini, "SlowBlink", "DistanceFeet", c.slowBlinkDistanceFeet);
		c.slowBlinkSideFeet = ReadF(ini, "SlowBlink", "SideFeet", c.slowBlinkSideFeet);
		c.slowBlinkRobe = ReadStr(ini, "SlowBlink", "Robe", c.slowBlinkRobe);
		c.campfireForm = ReadStr(ini, "SlowBlink", "CampfireForm", c.campfireForm);
		c.cookingSpitForm = ReadStr(ini, "SlowBlink", "CookingSpitForm", c.cookingSpitForm);
		c.invertCameraQuat = ReadB(ini, "Camera", "InvertCameraQuat", c.invertCameraQuat);
		c.showSticks = ReadB(ini, "Camera", "ShowSticks", c.showSticks);
	}
}
