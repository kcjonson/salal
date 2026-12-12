// ui_input: pointer dispatch. Three buttons count their clicks, one with a label that is its own hit
// so the click comes up from it; a knob dragged along a track through capture; a card whose parts
// can't be hit (pointerEvents: Unit) beside a container the pointer passes through; a disabled button
// that blocks what's under it without clicking, which shows below it; and a cursor for each. The
// last event is written under them all.

#include "Scenes.h"

#include <application/App.h>
#include <cedar/graphics/Color.h>
#include <cedar/primitives/Primitives.h>
#include <sitka/shapes/Rectangle.h>
#include <sitka/shapes/Text.h>

#include <algorithm>
#include <string>

namespace {

	constexpr const char* kSceneName = "ui_input";
	constexpr float		  kTrack = 300.0F;
	constexpr float		  kKnob = 24.0F;

	const cedar::Color kBackground(0.1F, 0.1F, 0.12F, 1.0F);
	const cedar::Color kButton(0.25F, 0.45F, 0.7F, 1.0F);
	const cedar::Color kButtonDown(0.18F, 0.32F, 0.5F, 1.0F);
	const cedar::Color kMuted(0.3F, 0.3F, 0.34F, 1.0F);
	const cedar::Color kLabel(0.85F, 0.85F, 0.6F, 1.0F);

	using sitka::Component;
	using sitka::PointerEvent;
	using sitka::Rectangle;
	using sitka::Ref;
	using sitka::Text;

	class UiInputScene final : public app::Scene {
	  public:
		const char* name() const override { return kSceneName; }

		void onEnter(app::App& /*app*/) override {
			root().get()->setLayout(
				{.display = sitka::Display::Flex,
				 .flexDirection = sitka::FlexDirection::Column,
				 .gap = 24.0F,
				 .padding = 24.0F,
				 .alignItems = sitka::AlignItems::Start}
			);
			Ref<Component> buttons = root().addChild<Component>({.layout = {.display = sitka::Display::Flex, .gap = 16.0F}});
			for (int i = 0; i < 3; ++i) {
				button(buttons, i);
			}
			slider();
			hitModes();
			status = root().addChild<Text>({.id = "status", .style = {.color = kLabel, .fontSize = 14.0F}, .text = "Nothing yet"});
		}

		void render(float /*alpha*/) override { cedar::Primitives::clear(kBackground); }

	  private:
		void show(const std::string& what) {
			if (Text* line = status.get()) {
				line->setText(what);
			}
		}

		void button(Ref<Component> row, int index) {
			const std::string name = "Button " + std::to_string(index + 1);
			Ref<Rectangle>	  made = row.addChild<Rectangle>({
				   .id = "button_" + std::to_string(index + 1),
				   .size = {140.0F, 44.0F},
				   .style = {.backgroundColor = kButton, .borderRadius = 6.0F},
				   .cursor = sitka::Cursor::Pointer,
				   .onClick =
					   [this, name, count = 0](PointerEvent& event) mutable {
						   ++count;
						   show(name + " clicked " + std::to_string(count) + (event.target != event.currentTarget ? " (from its label)" : ""));
					   },
				   .onPointerDown =
					   [](PointerEvent& event) { event.currentTarget->setStyle({.backgroundColor = kButtonDown, .borderRadius = 6.0F}); },
				   .onPointerUp =
					   [](PointerEvent& event) { event.currentTarget->setStyle({.backgroundColor = kButton, .borderRadius = 6.0F}); },
			   });
			made.addChild<Text>({
				.size = {140.0F, 44.0F},
				.style = {.textAlign = cedar::HorizontalAlign::Center, .verticalAlign = cedar::VerticalAlign::Middle},
				.text = name,
			});
		}

		// The knob takes the pointer on its press and follows it anywhere until the release. The rail under
		// it is decoration.
		void slider() {
			Ref<Component> track = root().addChild<Component>({.id = "track", .size = {kTrack, kKnob}, .margin = {4.0F, 0.0F}});
			track.addChild<Rectangle>({
				.position = {0.0F, (kKnob - 8.0F) * 0.5F},
				.size = {kTrack, 8.0F},
				.style = {.backgroundColor = kMuted, .borderRadius = 4.0F},
				.pointerEvents = sitka::PointerEvents::None,
			});
			track.addChild<Rectangle>({
				.id = "knob",
				.size = {kKnob, kKnob},
				.style = {.backgroundColor = cedar::Color::white(), .borderRadius = kKnob * 0.5F},
				.cursor = sitka::Cursor::ResizeHorizontal,
				.onPointerDown = [](PointerEvent& event) { event.currentTarget->capturePointer(); },
				.onPointerMove =
					[this](PointerEvent& event) {
						Component* knob = event.currentTarget;
						if (!knob->hasPointerCapture()) {
							return;
						}
						const float along = knob->parent().get()->screenToLocal(event.screen).x - (kKnob * 0.5F);
						knob->setPosition({std::clamp(along, 0.0F, kTrack - kKnob), knob->getPosition().y});
						show("Knob at " + std::to_string(static_cast<int>(100.0F * knob->getPosition().x / (kTrack - kKnob))) + "%");
					},
			});
		}

		void hitModes() {
			Ref<Component> row = root().addChild<Component>({.layout = {.display = sitka::Display::Flex, .gap = 16.0F}});
			Ref<Rectangle> card = row.addChild<Rectangle>({
				.id = "unit_card",
				.size = {180.0F, 80.0F},
				.style = {.backgroundColor = kMuted, .borderRadius = 6.0F},
				.pointerEvents = sitka::PointerEvents::Unit,
				.onClick = [this](PointerEvent& event) { show("Card clicked; target " + event.target->getId()); },
			});
			card.addChild<Text>(
				{.position = {10.0F, 10.0F},
				 .size = {160.0F, sitka::kAuto},
				 .style = {.fontSize = 13.0F},
				 .text = "Unit: the card is the hit",
				 .wrap = true}
			);

			Ref<Component> pass = row.addChild<Component>({.id = "passthrough", .size = {180.0F, 80.0F}});
			pass.addChild<Rectangle>({
				.id = "pass_child",
				.position = {20.0F, 20.0F},
				.size = {140.0F, 40.0F},
				.style = {.backgroundColor = kButton, .borderRadius = 4.0F},
				.cursor = sitka::Cursor::Crosshair,
				.onClick = [this](PointerEvent& /*event*/) { show("Through the container to its child"); },
			});

			Ref<Component> stack = row.addChild<Component>({.size = {180.0F, 80.0F}});
			stack.addChild<Rectangle>({
				.id = "under_disabled",
				.size = {180.0F, 80.0F},
				.style = {.backgroundColor = kButton},
				.onClick = [this](PointerEvent& /*event*/) { show("Under the disabled button, where it shows"); },
			});
			stack
				.addChild<Rectangle>({
					.id = "disabled",
					.enabled = false,
					.size = {180.0F, 60.0F},
					.style = {.backgroundColor = kMuted, .opacity = 0.9F},
					.zIndex = 1,
					.cursor = sitka::Cursor::NotAllowed,
					.onClick = [this](PointerEvent& /*event*/) { show("Disabled clicked: shouldn't happen"); },
				})
				.addChild<Text>(
					{.position = {10.0F, 12.0F},
					 .size = {160.0F, sitka::kAuto},
					 .style = {.fontSize = 13.0F},
					 .text = "Disabled, and in the way",
					 .wrap = true}
				);
		}

		Ref<Text> status;
	};

} // namespace

namespace sandbox {
	const SceneInfo kUiInputScene{.name = kSceneName, .make = makeScene<UiInputScene>};
} // namespace sandbox
