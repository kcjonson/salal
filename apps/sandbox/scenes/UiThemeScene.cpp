// ui_theme: the theme through ui's components (docs/ui-design.md, "Theme"). ui's theme styles on
// Rectangles and Texts, which restyle in place when the theme changes, and swatches computed from the
// theme: the tone set, the state layers over a control's colour, and the focus ring. T switches the
// sandbox's tokens (apps/sandbox/tokens/) between dark and light, whose button is ui's restyled on
// purpose; /api/state?what=scene has the mode and the load's diagnostics, which it also logs.

#include "Scenes.h"

#include <application/App.h>
#include <cedar/primitives/Primitives.h>
#include <cedar/utils/Log.h>
#include <sandbox_theme/Tokens.h>
#include <sitka/shapes/Rectangle.h>
#include <sitka/shapes/Text.h>
#include <sitka/theme/Tokens.h>
#include <sitka/theme/Variants.h>

#include <nlohmann/json.hpp>

#include <array>
#include <string>
#include <utility>
#include <vector>

namespace {

	constexpr const char* kSceneName = "ui_theme";

	using sitka::Component;
	using sitka::Rectangle;
	using sitka::Ref;
	using sitka::Text;
	namespace styles = sitka::styles;

	class UiThemeScene final : public app::Scene {
	  public:
		const char* name() const override { return kSceneName; }

		void onEnter(app::App& /*app*/) override {
			applyMode();
			Ref<Component> stage = root().addChild<Component>({.id = "stage", .position = {20.0F, 20.0F}, .size = {1000.0F, 660.0F}});
			stage.addChild<Text>({.id = "title", .style = styles::text::display, .text = "Theme"});
			stage.addChild<Text>(
				{.id = "hint", .position = {0.0F, 56.0F}, .style = styles::text::caption, .text = "T switches dark and light"}
			);
			surfaces(stage);
			type(stage);
			swatches = stage.addChild<Component>({.id = "swatches", .position = {0.0F, 420.0F}, .size = {1000.0F, 240.0F}});
			buildSwatches();
		}

		bool handleEvent(const sitka::InputEvent& event) override {
			if (event.type != sitka::InputEvent::Type::KeyDown || event.repeat || event.key != sitka::Key::T) {
				return false;
			}
			light = !light;
			applyMode();
			// The styled components restyled in place; the swatches are colours read from the theme.
			if (Component* old = swatches.get()) {
				Ref<Component> stage = old->parent();
				stage.get()->removeChild(swatches);
				swatches = stage.addChild<Component>({.id = "swatches", .position = {0.0F, 420.0F}, .size = {1000.0F, 240.0F}});
				buildSwatches();
			}
			return true;
		}

		void render(float /*alpha*/) override { cedar::Primitives::clear(ui().getTheme().get(sitka::tokens::color::surface::base)); }

		std::string exportState() const override {
			return nlohmann::json{{"mode", light ? "light" : "dark"}, {"diagnostics", diagnostics}}.dump();
		}

	  private:
		void applyMode() {
			sitka::ThemeLoad load =
				sitka::Theme::load({.tokens = &sandbox_theme::tokenTable(), .inputs = {{"theme", light ? "light" : "dark"}}});
			diagnostics.clear();
			for (const sitka::dtcg::Diagnostic& diagnostic : load.diagnostics) {
				diagnostics.push_back(diagnostic.text());
				switch (diagnostic.severity) {
					case sitka::dtcg::Diagnostic::Severity::Info:
						LOG_INFO(UI, "theme: %s", diagnostics.back().c_str());
						break;
					case sitka::dtcg::Diagnostic::Severity::Warning:
						LOG_WARNING(UI, "theme: %s", diagnostics.back().c_str());
						break;
					case sitka::dtcg::Diagnostic::Severity::Error:
						LOG_ERROR(UI, "theme: %s", diagnostics.back().c_str());
						break;
				}
			}
			ui().setTheme(std::move(load.theme));
		}

		static void surfaces(Ref<Component> stage) {
			const std::array<std::pair<const char*, sitka::Style>, 5> panes{{
				{"pane", styles::pane},
				{"inset", styles::inset},
				{"overlay", styles::overlay},
				{"button", styles::button},
				{"tooltip", styles::tooltip},
			}};
			for (std::size_t i = 0; i < panes.size(); ++i) {
				const float	   x = static_cast<float>(i) * 190.0F;
				Ref<Rectangle> pane = stage.addChild<Rectangle>(
					{.id = panes[i].first, .position = {x, 100.0F}, .size = {170.0F, 110.0F}, .style = panes[i].second}
				);
				pane.addChild<Text>({.position = {12.0F, 12.0F}, .style = styles::text::secondary, .text = panes[i].first});
			}
			// A theme style extended with a field of its own.
			stage.addChild<Rectangle>({
				.id = "pane_extended",
				.position = {0.0F, 230.0F},
				.size = {170.0F, 40.0F},
				.style = styles::pane.extend({.backgroundColor = cedar::Color(0.55F, 0.2F, 0.6F), .borderRadius = 12.0F}),
			});
		}

		static void type(Ref<Component> stage) {
			const std::array<std::pair<const char*, sitka::Style>, 5> roles{{
				{"Title", styles::text::title},
				{"Body", styles::text::body},
				{"Secondary", styles::text::secondary},
				{"Caption", styles::text::caption},
				{"Mono 0123456789", styles::text::mono},
			}};
			// A column, so each role takes its own line height.
			Ref<Component> column = stage.addChild<Component>({
				.id = "type",
				.position = {0.0F, 290.0F},
				.size = {400.0F, sitka::kAuto},
				.layout = {.display = sitka::Display::Flex, .flexDirection = sitka::FlexDirection::Column, .gap = 4.0F},
			});
			for (const auto& [label, style] : roles) {
				column.addChild<Text>({.style = style, .text = label});
			}
		}

		void buildSwatches() {
			const sitka::Theme& theme = ui().getTheme();
			const auto			swatch = [&](cedar::Vec2 at, cedar::Color color, const char* label) {
				 swatches.addChild<Rectangle>(
					 {.position = at, .size = {64.0F, 40.0F}, .style = {.backgroundColor = color, .borderRadius = 4.0F}}
				 );
				 swatches.addChild<Text>({.position = {at.x, at.y + 46.0F}, .style = styles::text::caption, .text = label});
			};
			const std::array<std::pair<sitka::Tone, const char*>, 6> tones{{
				{sitka::Tone::Default, "default"},
				{sitka::Tone::Accent, "accent"},
				{sitka::Tone::Info, "info"},
				{sitka::Tone::Positive, "positive"},
				{sitka::Tone::Warning, "warning"},
				{sitka::Tone::Danger, "danger"},
			}};
			for (std::size_t i = 0; i < tones.size(); ++i) {
				const sitka::ToneColors colors = sitka::toneColors(theme, tones[i].first);
				const float				x = static_cast<float>(i) * 80.0F;
				swatch({x, 0.0F}, colors.color, tones[i].second);
				swatch({x, 70.0F}, colors.subtle, "subtle");
			}

			const cedar::Color control = theme.get(sitka::tokens::color::surface::control);
			const std::array<std::pair<sitka::InteractionState, const char*>, 4> states{{
				{{}, "base"},
				{{.hovered = true}, "hover"},
				{{.hovered = true, .pressed = true}, "pressed"},
				{{.active = true}, "active"},
			}};
			for (std::size_t i = 0; i < states.size(); ++i) {
				swatch(
					{520.0F + static_cast<float>(i) * 80.0F, 0.0F},
					sitka::applyStateLayers(theme, control, states[i].first),
					states[i].second
				);
			}
			// A disabled control fades whole; here, its fill.
			cedar::Color disabled = control;
			disabled.a *= theme.get(sitka::tokens::state::disabled::opacity);
			swatch({520.0F + static_cast<float>(states.size()) * 80.0F, 0.0F}, disabled, "disabled");

			// The focus ring, drawn outside a control's box as its own outline, with the control inside it.
			const sitka::FocusRing ring = sitka::focusRing(theme);
			const float			   outset = ring.offset + ring.width;
			Ref<Rectangle>		   outline = swatches.addChild<Rectangle>({
						.position = {520.0F - outset, 70.0F - outset},
						.size = {64.0F + 2.0F * outset, 40.0F + 2.0F * outset},
						.style = {.backgroundColor = cedar::Color(0.0F, 0.0F, 0.0F, 0.0F), .borderColor = ring.color, .borderWidth = ring.width},
			});
			outline.addChild<Rectangle>(
				{.position = {outset, outset}, .size = {64.0F, 40.0F}, .style = {.backgroundColor = control, .borderRadius = 4.0F}}
			);
			swatches.addChild<Text>({.position = {520.0F, 116.0F}, .style = styles::text::caption, .text = "focus ring"});
		}

		Ref<Component>			 swatches;
		bool					 light = false;
		std::vector<std::string> diagnostics; // the last load's, as text
	};

} // namespace

namespace sandbox {
	const SceneInfo kUiThemeScene{.name = kSceneName, .make = makeScene<UiThemeScene>};
} // namespace sandbox
