// /api/input's events parsed into InputEvents, and the virtual pads' connections. No sockets.

#ifdef SALAL_DEV_SERVER

#include "DevServer/InputParser.h"

#include <gtest/gtest.h>

#include <array>
#include <string>
#include <utility>
#include <vector>

namespace app::detail {

	namespace {

		using sitka::DeviceId;
		using sitka::DeviceKind;
		using sitka::GamepadAxis;
		using sitka::GamepadButton;
		using sitka::InputEvent;
		using sitka::Key;
		using sitka::MouseButton;
		using Type = InputEvent::Type;

		constexpr DeviceId kMouse{.kind = DeviceKind::Mouse};
		constexpr DeviceId kKeyboard{.kind = DeviceKind::Keyboard};
		constexpr DeviceId kVpad0{.kind = DeviceKind::Gamepad, .index = 16};
		constexpr DeviceId kVpad3{.kind = DeviceKind::Gamepad, .index = 19};

		ParsedInput parse(std::vector<std::string> evs, InjectedDevices& devices) {
			return parseInputEvents(evs, devices);
		}

		ParsedInput parse(std::vector<std::string> evs, VirtualPads& pads) {
			InjectedDevices	  devices{.pads = pads};
			const ParsedInput parsed = parseInputEvents(evs, devices);
			pads = devices.pads;
			return parsed;
		}

		ParsedInput parse(std::vector<std::string> evs) {
			InjectedDevices devices{};
			return parseInputEvents(evs, devices);
		}

		std::string errorOf(const std::string& ev) {
			return parse({ev}).error;
		}

		void expectPointer(const InputEvent& event, Type type, float x, float y, MouseButton button = MouseButton::Left) {
			EXPECT_EQ(event.type, type);
			EXPECT_EQ(event.device, kMouse);
			EXPECT_EQ(event.position.x, x);
			EXPECT_EQ(event.position.y, y);
			EXPECT_EQ(event.mouseButton, button);
		}

	} // namespace

	// Each pointer event is led by an enter, so the injected pointer is in the window.
	TEST(InputParserTest, PointerEventsEnterTheWindowAndCarryTheirPositionAndButton) {
		const ParsedInput parsed = parse({"move,10,20", "down,1.5,2.5,right", "up,3,4,middle", "scroll,5,6,-2"});
		ASSERT_TRUE(parsed.error.empty()) << parsed.error;
		ASSERT_EQ(parsed.events.size(), 8U);
		for (std::size_t i = 0; i < parsed.events.size(); i += 2) {
			EXPECT_EQ(parsed.events[i].type, Type::PointerEnter) << i;
			EXPECT_EQ(parsed.events[i].device, kMouse) << i;
		}
		expectPointer(parsed.events[1], Type::PointerMove, 10.0F, 20.0F);
		expectPointer(parsed.events[3], Type::PointerDown, 1.5F, 2.5F, MouseButton::Right);
		expectPointer(parsed.events[5], Type::PointerUp, 3.0F, 4.0F, MouseButton::Middle);
		expectPointer(parsed.events[7], Type::Scroll, 5.0F, 6.0F);
		EXPECT_EQ(parsed.events[7].scroll.x, 0.0F);
		EXPECT_EQ(parsed.events[7].scroll.y, -2.0F);
	}

	TEST(InputParserTest, AClickIsAnEnterAMoveADownAndAnUp) {
		const ParsedInput parsed = parse({"click,7,8"});
		ASSERT_EQ(parsed.events.size(), 4U);
		EXPECT_EQ(parsed.events[0].type, Type::PointerEnter);
		expectPointer(parsed.events[1], Type::PointerMove, 7.0F, 8.0F);
		expectPointer(parsed.events[2], Type::PointerDown, 7.0F, 8.0F);
		expectPointer(parsed.events[3], Type::PointerUp, 7.0F, 8.0F);
	}

	TEST(InputParserTest, ADragIsAnEnterAPressFourMovesAlongAndARelease) {
		const ParsedInput parsed = parse({"drag,10,20,50,100"});
		ASSERT_TRUE(parsed.error.empty()) << parsed.error;
		ASSERT_EQ(parsed.events.size(), 8U);
		EXPECT_EQ(parsed.events[0].type, Type::PointerEnter);
		expectPointer(parsed.events[1], Type::PointerMove, 10.0F, 20.0F);
		expectPointer(parsed.events[2], Type::PointerDown, 10.0F, 20.0F);
		expectPointer(parsed.events[3], Type::PointerMove, 20.0F, 40.0F);
		expectPointer(parsed.events[4], Type::PointerMove, 30.0F, 60.0F);
		expectPointer(parsed.events[5], Type::PointerMove, 40.0F, 80.0F);
		expectPointer(parsed.events[6], Type::PointerMove, 50.0F, 100.0F);
		expectPointer(parsed.events[7], Type::PointerUp, 50.0F, 100.0F);
		EXPECT_EQ(errorOf("drag,1,2,3"), "expected drag,x0,y0,x1,y1");
		EXPECT_EQ(errorOf("drag,1,2,3,y"), "non-numeric coordinates");
	}

	TEST(InputParserTest, KeysByLetterDigitFunctionOrName) {
		const ParsedInput parsed =
			parse({"keydown,r", "keyup,R", "keydown,7", "keydown,F1", "keydown,f12", "keyup,Escape", "keyup,esc", "keydown,PageDown"});
		ASSERT_TRUE(parsed.error.empty()) << parsed.error;
		const std::vector<std::pair<Type, Key>> expected{
			{Type::KeyDown, Key::R},
			{Type::KeyUp, Key::R},
			{Type::KeyDown, Key::Num7},
			{Type::KeyDown, Key::F1},
			{Type::KeyDown, Key::F12},
			{Type::KeyUp, Key::Escape},
			{Type::KeyUp, Key::Escape},
			{Type::KeyDown, Key::PageDown},
		};
		ASSERT_EQ(parsed.events.size(), expected.size());
		for (std::size_t i = 0; i < expected.size(); ++i) {
			EXPECT_EQ(parsed.events[i].type, expected[i].first) << i;
			EXPECT_EQ(parsed.events[i].key, expected[i].second) << i;
			EXPECT_EQ(parsed.events[i].device, kKeyboard) << i;
		}
	}

	// A held modifier is on every key, down, up and scroll event after its press, until its release, as
	// the platform sets mods; moves and chars carry none.
	TEST(InputParserTest, AHeldModifierIsOnTheKeyButtonAndScrollEventsUntilItsRelease) {
		InjectedDevices	  devices{};
		const ParsedInput held = parse({"keydown,ctrl", "keydown,Shift", "click,1,2", "char,65", "scroll,1,2,1", "keydown,s"}, devices);
		ASSERT_TRUE(held.error.empty()) << held.error;
		constexpr std::uint8_t							 kBoth = sitka::ModControl | sitka::ModShift;
		const std::vector<std::pair<Type, std::uint8_t>> expected{
			{Type::KeyDown, sitka::ModControl},
			{Type::KeyDown, kBoth},
			{Type::PointerEnter, 0},
			{Type::PointerMove, 0},
			{Type::PointerDown, kBoth},
			{Type::PointerUp, kBoth},
			{Type::Char, 0},
			{Type::PointerEnter, 0},
			{Type::Scroll, kBoth},
			{Type::KeyDown, kBoth},
		};
		ASSERT_EQ(held.events.size(), expected.size());
		for (std::size_t i = 0; i < expected.size(); ++i) {
			EXPECT_EQ(held.events[i].type, expected[i].first) << i;
			EXPECT_EQ(held.events[i].mods, expected[i].second) << i;
		}
		EXPECT_EQ(held.events[0].key, Key::LeftControl);
		EXPECT_EQ(devices.mods, kBoth);

		// Held across requests, through a drag, until each is released.
		const ParsedInput dragged =
			parse({"drag,0,0,40,0", "keyup,shift", "click,5,5", "keyup,CTRL", "click,6,6", "scroll,6,6,1"}, devices);
		ASSERT_TRUE(dragged.error.empty()) << dragged.error;
		ASSERT_EQ(dragged.events.size(), 8U + 1U + 4U + 1U + 4U + 2U);
		EXPECT_EQ(dragged.events[2].type, Type::PointerDown);
		EXPECT_EQ(dragged.events[2].mods, kBoth);
		EXPECT_EQ(dragged.events[3].mods, 0); // a move along
		EXPECT_EQ(dragged.events[7].type, Type::PointerUp);
		EXPECT_EQ(dragged.events[7].mods, kBoth);
		EXPECT_EQ(dragged.events[8].type, Type::KeyUp);
		EXPECT_EQ(dragged.events[8].mods, sitka::ModControl); // its own release clears its bit
		EXPECT_EQ(dragged.events[11].mods, sitka::ModControl);
		EXPECT_EQ(dragged.events[13].type, Type::KeyUp);
		EXPECT_EQ(dragged.events[13].mods, 0);
		EXPECT_EQ(dragged.events[16].mods, 0);
		EXPECT_EQ(dragged.events[19].type, Type::Scroll);
		EXPECT_EQ(dragged.events[19].mods, 0);
		EXPECT_EQ(devices.mods, 0);

		const ParsedInput others = parse({"keydown,alt", "keydown,super", "down,1,1,right"}, devices);
		ASSERT_TRUE(others.error.empty()) << others.error;
		EXPECT_EQ(others.events.back().mods, sitka::ModAlt | sitka::ModSuper);
	}

	TEST(InputParserTest, AFailedRequestLeavesTheHeldModifiersAsTheyWere) {
		InjectedDevices devices{};
		EXPECT_FALSE(parse({"keydown,ctrl", "bogus"}, devices).error.empty());
		EXPECT_EQ(devices.mods, 0);
	}

	TEST(InputParserTest, ACharIsAUnicodeScalarValue) {
		const ParsedInput parsed = parse({"char,65", "char,0x1F600", "char,U+e9"});
		ASSERT_TRUE(parsed.error.empty()) << parsed.error;
		ASSERT_EQ(parsed.events.size(), 3U);
		EXPECT_EQ(parsed.events[0].type, Type::Char);
		EXPECT_EQ(parsed.events[0].device, kKeyboard);
		EXPECT_EQ(parsed.events[0].codepoint, U'A');
		EXPECT_EQ(parsed.events[1].codepoint, U'\U0001F600');
		EXPECT_EQ(parsed.events[2].codepoint, U'\u00E9');

		const std::string error = "a codepoint is a Unicode scalar value, decimal or hex after 0x or U+";
		EXPECT_EQ(errorOf("char,0"), error);
		EXPECT_EQ(errorOf("char,0xD800"), error);
		EXPECT_EQ(errorOf("char,0x110000"), error);
		EXPECT_EQ(errorOf("char,A"), error);
		EXPECT_EQ(errorOf("char,"), error);
		EXPECT_EQ(errorOf("char,65,66"), "expected char,<codepoint>");
	}

	TEST(InputParserTest, VirtualPadsConnectTakeInputAndDisconnect) {
		VirtualPads		  pads{};
		const ParsedInput parsed = parse(
			{"connect,vpad0",
			 "pad,vpad0,A,down",
			 "pad,vpad0,dpadleft,up",
			 "axis,vpad0,RightTrigger,0.75",
			 "disconnect,vpad0",
			 "connect,vpad3"},
			pads
		);
		ASSERT_TRUE(parsed.error.empty()) << parsed.error;
		ASSERT_EQ(parsed.events.size(), 6U);
		EXPECT_EQ(parsed.events[0].type, Type::DeviceConnected);
		EXPECT_EQ(parsed.events[0].device, kVpad0);
		EXPECT_EQ(parsed.events[1].type, Type::ButtonDown);
		EXPECT_EQ(parsed.events[1].button, GamepadButton::A);
		EXPECT_EQ(parsed.events[1].device, kVpad0);
		EXPECT_EQ(parsed.events[2].type, Type::ButtonUp);
		EXPECT_EQ(parsed.events[2].button, GamepadButton::DpadLeft);
		EXPECT_EQ(parsed.events[3].type, Type::Axis);
		EXPECT_EQ(parsed.events[3].axis, GamepadAxis::RightTrigger);
		EXPECT_EQ(parsed.events[3].value, 0.75F);
		EXPECT_EQ(parsed.events[4].type, Type::DeviceDisconnected);
		EXPECT_EQ(parsed.events[4].device, kVpad0);
		EXPECT_EQ(parsed.events[5].type, Type::DeviceConnected);
		EXPECT_EQ(parsed.events[5].device, kVpad3);
		EXPECT_EQ(pads, (VirtualPads{false, false, false, true}));
	}

	TEST(InputParserTest, APadTakesInputOnlyWhileConnected) {
		VirtualPads pads{};
		EXPECT_EQ(parse({"pad,vpad1,a,down"}, pads).error, "vpad1 isn't connected (connect,vpad1 first)");
		EXPECT_EQ(parse({"axis,vpad1,leftx,0"}, pads).error, "vpad1 isn't connected (connect,vpad1 first)");
		EXPECT_EQ(parse({"disconnect,vpad1"}, pads).error, "vpad1 isn't connected");
		ASSERT_TRUE(parse({"connect,vpad1"}, pads).error.empty());
		EXPECT_EQ(parse({"connect,vpad1"}, pads).error, "vpad1 is already connected");
		EXPECT_TRUE(parse({"pad,vpad1,a,down"}, pads).error.empty());
	}

	TEST(InputParserTest, VirtualPadsAreVpad0ToVpad3) {
		const std::string error = "unknown device 'vpad4' (expected vpad0 to vpad3)";
		EXPECT_EQ(errorOf("connect,vpad4"), error);
		EXPECT_EQ(errorOf("connect,vpad-1"), "unknown device 'vpad-1' (expected vpad0 to vpad3)");
		EXPECT_EQ(errorOf("connect,0"), "unknown device '0' (expected vpad0 to vpad3)");
		EXPECT_EQ(errorOf("connect,vpad"), "unknown device 'vpad' (expected vpad0 to vpad3)");
		EXPECT_EQ(errorOf("pad,vpad9,a,down"), "unknown device 'vpad9' (expected vpad0 to vpad3)");
	}

	TEST(InputParserTest, PadButtonsAndAxesByName) {
		VirtualPads pads{true, false, false, false};
		EXPECT_EQ(parse({"pad,vpad0,select,down"}, pads).error, "unknown pad button 'select'");
		EXPECT_EQ(parse({"pad,vpad0,a,press"}, pads).error, "a pad button goes down or up");
		EXPECT_EQ(parse({"axis,vpad0,leftz,0"}, pads).error, "unknown pad axis 'leftz'");
		EXPECT_EQ(parse({"axis,vpad0,leftx,1.5"}, pads).error, "an axis value is a number from -1 to 1");
		EXPECT_EQ(parse({"axis,vpad0,leftx,nan"}, pads).error, "an axis value is a number from -1 to 1");
		EXPECT_EQ(parse({"axis,vpad0,leftx,-1"}, pads).events.at(0).value, -1.0F);
	}

	TEST(InputParserTest, AllOrNothing) {
		VirtualPads		  pads{};
		const ParsedInput parsed = parse({"connect,vpad2", "keydown,A", "bogus"}, pads);
		EXPECT_EQ(
			parsed.error, "unknown event type (expected move|down|up|click|drag|scroll|keydown|keyup|char|pad|axis|connect|disconnect)"
		);
		EXPECT_EQ(parsed.failed, "bogus");
		EXPECT_TRUE(parsed.events.empty());
		EXPECT_EQ(pads, VirtualPads{});
	}

	TEST(InputParserTest, MalformedEvents) {
		EXPECT_EQ(errorOf(""), "empty event");
		EXPECT_EQ(errorOf("move,1"), "expected move,x,y");
		EXPECT_EQ(errorOf("move,1,2,left"), "expected move,x,y");
		EXPECT_EQ(errorOf("click,1"), "expected click,x,y[,left|right|middle]");
		EXPECT_EQ(errorOf("down,1,2,left,4"), "expected down,x,y[,left|right|middle]");
		EXPECT_EQ(errorOf("click,a,2"), "non-numeric coordinates");
		EXPECT_EQ(errorOf("click,1,2x"), "non-numeric coordinates");
		EXPECT_EQ(errorOf("down,1,2,back"), "unknown button (expected left|right|middle)");
		EXPECT_EQ(errorOf("scroll,1,2"), "expected scroll,x,y,delta");
		EXPECT_EQ(errorOf("scroll,1,2,up"), "non-numeric scroll delta");
		EXPECT_EQ(errorOf("keydown"), "key event requires a key name (e.g. keydown,R)");
		EXPECT_EQ(errorOf("keydown,"), "key event requires a key name (e.g. keydown,R)");
		EXPECT_EQ(errorOf("keydown,F13"), "unknown key 'F13'");
		EXPECT_EQ(errorOf("keydown,hyper"), "unknown key 'hyper'");
		EXPECT_EQ(errorOf("keydown,a,b"), "expected keydown,<key> or keyup,<key>");
	}

	// Every name the grammar takes, against the enum value it must give, written out here rather than
	// read back from the parser's tables: worldsim's key names, and foundation's pad layout.
	TEST(InputParserTest, EveryNameParsesToItsEnum) {
		const std::array<std::pair<std::string, GamepadButton>, static_cast<std::size_t>(GamepadButton::Count)> buttons{{
			{"a", GamepadButton::A},
			{"b", GamepadButton::B},
			{"x", GamepadButton::X},
			{"y", GamepadButton::Y},
			{"leftbumper", GamepadButton::LeftBumper},
			{"rightbumper", GamepadButton::RightBumper},
			{"back", GamepadButton::Back},
			{"start", GamepadButton::Start},
			{"guide", GamepadButton::Guide},
			{"leftthumb", GamepadButton::LeftThumb},
			{"rightthumb", GamepadButton::RightThumb},
			{"dpadup", GamepadButton::DpadUp},
			{"dpadright", GamepadButton::DpadRight},
			{"dpaddown", GamepadButton::DpadDown},
			{"dpadleft", GamepadButton::DpadLeft},
		}};
		const std::array<std::pair<std::string, GamepadAxis>, static_cast<std::size_t>(GamepadAxis::Count)>		axes{{
			{"leftx", GamepadAxis::LeftX},
			{"lefty", GamepadAxis::LeftY},
			{"rightx", GamepadAxis::RightX},
			{"righty", GamepadAxis::RightY},
			{"lefttrigger", GamepadAxis::LeftTrigger},
			{"righttrigger", GamepadAxis::RightTrigger},
		}};
		std::vector<std::pair<std::string, Key>>																keys{
																		   {"space", Key::Space},		  {"escape", Key::Escape},	   {"esc", Key::Escape},
																		   {"enter", Key::Enter},		  {"return", Key::Enter},	   {"tab", Key::Tab},
																		   {"backspace", Key::Backspace}, {"delete", Key::Delete},	   {"del", Key::Delete},
																		   {"insert", Key::Insert},		  {"home", Key::Home},		   {"end", Key::End},
																		   {"pageup", Key::PageUp},		  {"pagedown", Key::PageDown}, {"up", Key::Up},
																		   {"down", Key::Down},			  {"left", Key::Left},		   {"right", Key::Right},
																		   {"shift", Key::LeftShift},	  {"ctrl", Key::LeftControl},  {"control", Key::LeftControl},
																		   {"alt", Key::LeftAlt},		  {"super", Key::LeftSuper},
		   };
		for (int letter = 0; letter < 26; ++letter) {
			keys.emplace_back(std::string(1, static_cast<char>('a' + letter)), static_cast<Key>(static_cast<int>(Key::A) + letter));
		}
		for (int digit = 0; digit < 10; ++digit) {
			keys.emplace_back(std::string(1, static_cast<char>('0' + digit)), static_cast<Key>(static_cast<int>(Key::Num0) + digit));
		}
		for (int function = 1; function <= 12; ++function) {
			keys.emplace_back("F" + std::to_string(function), static_cast<Key>(static_cast<int>(Key::F1) + function - 1));
		}
		ASSERT_EQ(keys.size(), 23U + 26U + 10U + 12U);

		VirtualPads pads{true, false, false, false};
		for (const auto& [name, button] : buttons) {
			const ParsedInput parsed = parse({"pad,vpad0," + name + ",down"}, pads);
			ASSERT_EQ(parsed.events.size(), 1U) << name << ": " << parsed.error;
			EXPECT_EQ(parsed.events[0].button, button) << name;
		}
		for (const auto& [name, axis] : axes) {
			const ParsedInput parsed = parse({"axis,vpad0," + name + ",0.5"}, pads);
			ASSERT_EQ(parsed.events.size(), 1U) << name << ": " << parsed.error;
			EXPECT_EQ(parsed.events[0].axis, axis) << name;
		}
		for (const auto& [name, key] : keys) {
			const ParsedInput parsed = parse({"keydown," + name});
			ASSERT_EQ(parsed.events.size(), 1U) << name << ": " << parsed.error;
			EXPECT_EQ(parsed.events[0].key, key) << name;
		}
		EXPECT_EQ(errorOf("pad,vpad0,,down"), "vpad0 isn't connected (connect,vpad0 first)");
		EXPECT_EQ(parse({"pad,vpad0,,down"}, pads).error, "unknown pad button ''");
	}

} // namespace app::detail

#endif
