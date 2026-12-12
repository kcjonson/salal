// ui_icons: sitka::Icon from the sandbox's own icons (apps/sandbox/icons/, built by sitka_icons()):
// every icon at the sizes a UI uses, tinted in the theme's tones, an icon beside text in one
// glyph run, and a name the atlas doesn't have, which draws nothing.

#include "Scenes.h"

#include <application/App.h>
#include <cedar/primitives/Primitives.h>
#include <sandbox_icons/Icons.h>
#include <sitka/shapes/Icon.h>
#include <sitka/shapes/Text.h>
#include <sitka/theme/Tokens.h>
#include <sitka/theme/Variants.h>

#include <array>
#include <string>

namespace {

	constexpr const char* kSceneName = "ui_icons";

	using sitka::Component;
	using sitka::Icon;
	using sitka::Ref;
	using sitka::Text;
	namespace styles = sitka::styles;

	constexpr std::array<const char*, 6> kNames{"arrow-up", "caret-down", "check", "close", "frame", "heart"};

	class UiIconsScene final : public app::Scene {
	  public:
		const char* name() const override { return kSceneName; }

		void onEnter(app::App& /*app*/) override {
			ui().icons().add(sandbox_icons::iconAtlas());
			Ref<Component> stage = root().addChild<Component>({.id = "stage", .position = {20.0F, 20.0F}, .size = {1000.0F, 660.0F}});
			stage.addChild<Text>({.id = "title", .style = styles::text::display, .text = "Icons"});
			sizes(stage);
			tones(stage);
			besideText(stage);
		}

		void render(float /*alpha*/) override { cedar::Primitives::clear(ui().getTheme().get(sitka::tokens::color::surface::base)); }

	  private:
		static void sizes(Ref<Component> stage) {
			constexpr std::array<float, 6> kSizes{12.0F, 16.0F, 24.0F, 32.0F, 48.0F, 96.0F};
			constexpr float				   kColumn = 112.0F; // the largest size and a gap
			for (std::size_t i = 0; i < kNames.size(); ++i) {
				stage.addChild<Text>(
					{.position = {100.0F + static_cast<float>(i) * kColumn, 60.0F}, .style = styles::text::caption, .text = kNames[i]}
				);
			}
			// A row a size, as tall as it.
			float y = 84.0F;
			for (const float size : kSizes) {
				const std::string px = std::to_string(static_cast<int>(size));
				stage.addChild<Text>({.position = {0.0F, y}, .style = styles::text::caption, .text = px + " px"});
				for (std::size_t i = 0; i < kNames.size(); ++i) {
					stage.addChild<Icon>(
						{.id = std::string(kNames[i]) + "_" + px,
						 .position = {100.0F + static_cast<float>(i) * kColumn, y},
						 .size = {size, size},
						 .name = kNames[i]}
					);
				}
				y += size + 16.0F;
			}
		}

		void tones(Ref<Component> stage) {
			const std::array<sitka::Tone, 6> kTones{
				sitka::Tone::Default,
				sitka::Tone::Accent,
				sitka::Tone::Info,
				sitka::Tone::Positive,
				sitka::Tone::Warning,
				sitka::Tone::Danger
			};
			for (std::size_t i = 0; i < kTones.size(); ++i) {
				stage.addChild<Icon>({
					.position = {static_cast<float>(i) * 44.0F, 400.0F},
					.size = {32.0F, 32.0F},
					.style = {.color = sitka::toneColors(ui().getTheme(), kTones[i]).color},
					.name = kNames[i],
				});
			}
		}

		static void besideText(Ref<Component> stage) {
			Ref<Component> row = stage.addChild<Component>({.id = "inline", .position = {0.0F, 460.0F}, .size = {400.0F, 24.0F}});
			row.addChild<Icon>({.position = {0.0F, 2.0F}, .size = {20.0F, 20.0F}, .name = "check"});
			row.addChild<Text>({.position = {26.0F, 2.0F}, .style = styles::text::body, .text = "Saved, an icon beside its label"});
			stage.addChild<Text>(
				{.position = {0.0F, 500.0F}, .style = styles::text::caption, .text = "Below: \"missing\", which the atlas lacks"}
			);
			stage.addChild<Icon>({.id = "missing", .position = {0.0F, 520.0F}, .size = {32.0F, 32.0F}, .name = "missing"});
		}
	};

} // namespace

namespace sandbox {
	const SceneInfo kUiIconsScene{.name = kSceneName, .make = makeScene<UiIconsScene>};
} // namespace sandbox
