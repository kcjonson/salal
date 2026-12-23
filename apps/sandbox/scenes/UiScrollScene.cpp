// ui_scroll: Overflow::Scroll, after worldsim's ui-sandbox scroll scene. A list of forty rows that
// light up under the pointer, so hover follows rows scrolled under a still pointer; a scroller inside
// another, so the wheel stays with the inner one to its end and only a new sequence moves the outer;
// a long wrapped text; and a row wider than its scroller, which Shift and the wheel move sideways.
// The first three have a thumb to drag and a track that pages.

#include "Scenes.h"

#include <application/App.h>
#include <cedar/graphics/Color.h>
#include <cedar/primitives/Primitives.h>
#include <sitka/shapes/Rectangle.h>
#include <sitka/shapes/Text.h>

#include <string>

namespace {

	constexpr const char* kSceneName = "ui_scroll";

	const cedar::Color kBackground(0.1F, 0.1F, 0.12F, 1.0F);
	const cedar::Color kFrame(0.17F, 0.17F, 0.22F, 1.0F);
	const cedar::Color kRow(0.24F, 0.26F, 0.32F, 1.0F);
	const cedar::Color kRowHot(0.35F, 0.5F, 0.75F, 1.0F);
	const cedar::Color kLabel(0.85F, 0.85F, 0.6F, 1.0F);

	using sitka::Component;
	using sitka::Rectangle;
	using sitka::Ref;
	using sitka::Text;

	sitka::Layout column(float gap, sitka::Edges padding = {}) {
		return {.display = sitka::Display::Flex, .flexDirection = sitka::FlexDirection::Column, .gap = gap, .padding = padding};
	}

	// A row that lights while the pointer is over it.
	void hotRow(Ref<Component> list, const std::string& label, float height) {
		Ref<Rectangle> row = list.addChild<Rectangle>({
			.size = {sitka::kAuto, height},
			.style = {.backgroundColor = kRow, .borderRadius = 4.0F},
			.onPointerEnter =
				[](sitka::PointerEvent& event) { event.currentTarget->setStyle({.backgroundColor = kRowHot, .borderRadius = 4.0F}); },
			.onPointerLeave =
				[](sitka::PointerEvent& event) { event.currentTarget->setStyle({.backgroundColor = kRow, .borderRadius = 4.0F}); },
		});
		row.addChild<Text>({.position = {10.0F, (height - 16.0F) * 0.5F}, .style = {.fontSize = 13.0F}, .text = label});
	}

	class UiScrollScene final : public app::Scene {
	  public:
		const char* name() const override { return kSceneName; }

		void onEnter(app::App& /*app*/) override {
			sitka::Layout stage{
				.display = sitka::Display::Flex,
				.flexDirection = sitka::FlexDirection::Row,
				.gap = 24.0F,
				.padding = 24.0F,
				.alignItems = sitka::AlignItems::Start
			};
			root().get()->setLayout(stage);

			Ref<Component> list = captioned("Forty rows, hover follows the scroll", {260.0F, 360.0F});
			for (int i = 0; i < 40; ++i) {
				hotRow(list, "Row " + std::to_string(i + 1), 32.0F);
			}

			Ref<Component> outer = captioned("A scroller in a scroller", {260.0F, 360.0F});
			outer.addChild<Text>(
				{.style = {.color = kLabel, .fontSize = 12.0F}, .text = "The inner list keeps the wheel to its end.", .wrap = true}
			);
			Ref<Component> inner = outer.addChild<Rectangle>({
				.id = "inner",
				.size = {sitka::kAuto, 160.0F},
				.layout = column(2.0F, 4.0F),
				.style = {.backgroundColor = cedar::Color(0.12F, 0.12F, 0.16F)},
				.overflow = sitka::Overflow::Scroll,
			});
			for (int i = 0; i < 12; ++i) {
				hotRow(inner, "Inner " + std::to_string(i + 1), 28.0F);
			}
			for (int i = 0; i < 12; ++i) {
				hotRow(outer, "Outer " + std::to_string(i + 1), 32.0F);
			}

			Ref<Component> reading = captioned("A long text", {260.0F, 360.0F});
			std::string	   passage;
			for (int i = 0; i < 12; ++i) {
				passage += "Paragraph " + std::to_string(i + 1) +
						   ": a scroller measures its children, scrolls over their union and its padding, and its flex children don't "
						   "shrink to fit, so the text keeps the height its wrapping gives it.\n";
			}
			reading.addChild<Text>({.id = "passage", .style = {.fontSize = 13.0F}, .text = passage, .wrap = true});

			Ref<Component> wide = captioned("Shift and the wheel go sideways", {200.0F, 60.0F});
			Ref<Component> cells =
				wide.addChild<Component>({.size = {764.0F, 32.0F}, .layout = {.display = sitka::Display::Flex, .gap = 4.0F}});
			for (int i = 0; i < 12; ++i) {
				cells.addChild<Rectangle>({.size = {60.0F, 32.0F}, .style = {.backgroundColor = kRow, .borderRadius = 4.0F}})
					.addChild<Text>({.position = {10.0F, 8.0F}, .style = {.fontSize = 13.0F}, .text = std::to_string(i + 1)});
			}
		}

		void render(float /*alpha*/) override { cedar::Primitives::clear(kBackground); }

	  private:
		// A caption over a framed scroller, which it returns.
		Ref<Component> captioned(const char* caption, sitka::Size size) {
			Ref<Component> cell = root().addChild<Component>({.layout = column(6.0F)});
			cell.addChild<Text>({.style = {.color = kLabel, .fontSize = 14.0F}, .text = caption});
			return cell.addChild<Rectangle>({
				.id = caption,
				.size = size,
				.layout = column(4.0F, {6.0F, 14.0F, 6.0F, 6.0F}),
				.style = {.backgroundColor = kFrame},
				.overflow = sitka::Overflow::Scroll,
			});
		}
	};

} // namespace

namespace sandbox {
	const SceneInfo kUiScrollScene{.name = kSceneName, .make = makeScene<UiScrollScene>};
} // namespace sandbox
