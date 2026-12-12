// mesh_edge: an instanced mesh's edge strips (cedar's docs/edge-coverage.md). One bar, turned 20
// degrees, drawn from half its size to 16 times it in three rows. With edge sides its edge is one
// pixel soft at every size. With none it is hard, stepped along the slope. With its strip faded by
// the vertices' alpha instead, the fade is a strip wide and blurs as the bar grows. A translucent
// pair with edge sides crosses on the right.

#include "DesignCanvas.h"
#include "Scenes.h"

#include <cedar/graphics/Color.h>
#include <cedar/primitives/InstanceData.h>
#include <cedar/primitives/Primitives.h>
#include <cedar/vector/Types.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <string>

namespace {

	namespace Primitives = cedar::Primitives;

	constexpr const char* kSceneName = "mesh_edge";
	constexpr float		  kTurn = 20.0F * std::numbers::pi_v<float> / 180.0F;
	constexpr float		  kCanvasWidth = 1280.0F;
	constexpr float		  kCanvasHeight = 720.0F;
	constexpr float		  kHalfLength = 7.0F; // the bar's outline, in mesh units, a canvas unit each at size 1
	constexpr float		  kHalfThickness = 1.5F;
	constexpr float		  kStripWidth = 1.0F;

	const cedar::Color kBackground(0.08F, 0.08F, 0.11F, 1.0F);
	const cedar::Color kLabel(0.75F, 0.75F, 0.8F, 1.0F);
	const cedar::Color kStone(0.86F, 0.82F, 0.72F, 1.0F);

	constexpr std::array<float, 6> kSizes = {0.5F, 1.0F, 2.0F, 4.0F, 8.0F, 16.0F};

	enum class Edge : uint8_t { Sides, None, AlphaFade };

	// The bar: a solid box half a strip inside its outline, and a strip round it half a strip
	// either side of the outline, mitred at the corners. The strip's inner corners are the solid's.
	cedar::TessellatedMesh bar(Edge edge, const cedar::Color& fill) {
		const float			   half = kStripWidth * 0.5F;
		cedar::TessellatedMesh mesh;
		for (const float reach : {-half, half}) {
			const float x = kHalfLength + reach;
			const float y = kHalfThickness + reach;
			mesh.vertices.insert(mesh.vertices.end(), {{-x, -y}, {x, -y}, {x, y}, {-x, y}});
		}
		mesh.colors.assign(mesh.vertices.size(), fill);
		mesh.indices = {0, 1, 2, 0, 2, 3};
		for (uint16_t corner = 0; corner < 4; ++corner) {
			const auto next = static_cast<uint16_t>((corner + 1) % 4);
			const auto outer = static_cast<uint16_t>(corner + 4);
			const auto outerNext = static_cast<uint16_t>(next + 4);
			mesh.indices.insert(mesh.indices.end(), {corner, outer, outerNext, corner, outerNext, next});
		}
		if (edge == Edge::Sides) {
			mesh.edgeSides = {0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 1.0F, 1.0F, 1.0F};
		} else if (edge == Edge::AlphaFade) {
			for (size_t outer = 4; outer < mesh.colors.size(); ++outer) {
				mesh.colors[outer].a = 0.0F;
			}
		}
		return mesh;
	}

	class MeshEdgeScene final : public app::Scene {
	  public:
		const char* name() const override { return kSceneName; }

		void onEnter(app::App& /*app*/) override {
			edged = Primitives::uploadInstancedMesh(bar(Edge::Sides, kStone), 8);
			hard = Primitives::uploadInstancedMesh(bar(Edge::None, kStone), 8);
			faded = Primitives::uploadInstancedMesh(bar(Edge::AlphaFade, kStone), 8);
		}

		void onExit() override {
			edged = {};
			hard = {};
			faded = {};
		}

		void render(float /*alpha*/) override {
			Primitives::clear(kBackground);
			// The design canvas for the labels, and a camera that puts the world on it for the
			// meshes, which no transform moves: the canvas's centre at the window's, at its scale.
			const cedar::Mat4			  canvas = sandbox::designCanvas(kCanvasWidth, kCanvasHeight);
			const Primitives::WorldCamera camera{.position = {kCanvasWidth * 0.5F, kCanvasHeight * 0.5F}, .zoom = canvas[0][0]};
			Primitives::PushTransform(canvas);

			Primitives::drawText(
				{.text = "mesh edge strips: one bar from half its size to 16 times it",
				 .position = {40.0F, 24.0F},
				 .scale = 1.5F,
				 .color = cedar::Color::white()}
			);
			struct Row {
				const cedar::InstancedMeshHandle* mesh;
				const char*						  label;
			};
			const std::array<Row, 3> rows = {{
				{.mesh = &edged, .label = "edge sides: one pixel soft at every size"},
				{.mesh = &hard, .label = "no edge sides: hard"},
				{.mesh = &faded, .label = "the strip faded by vertex alpha: a strip wide, so it blurs"},
			}};
			for (size_t row = 0; row < rows.size(); ++row) {
				const float top = 90.0F + (200.0F * static_cast<float>(row));
				Primitives::drawText({.text = rows[row].label, .position = {40.0F, top}, .color = kLabel});
				std::array<cedar::InstanceData, kSizes.size()> instances;
				float										   left = 60.0F;
				for (size_t column = 0; column < kSizes.size(); ++column) {
					const float reach = kHalfLength * kSizes[column];
					instances[column] = cedar::InstanceData({left + reach, top + 100.0F}, kTurn, kSizes[column], cedar::Vec4(1.0F));
					left += (2.0F * reach) + 36.0F;
				}
				Primitives::drawInstanced(*rows[row].mesh, instances.data(), static_cast<uint32_t>(instances.size()), camera);
			}

			// Two translucent bars crossing: where they overlap the edges still meet a pixel soft.
			const std::array<cedar::InstanceData, 2> crossing = {
				cedar::InstanceData({1020.0F, 360.0F}, kTurn, 24.0F, cedar::Vec4(0.35F, 0.75F, 0.95F, 0.6F)),
				cedar::InstanceData({1020.0F, 360.0F}, -kTurn * 2.0F, 24.0F, cedar::Vec4(0.95F, 0.55F, 0.3F, 0.6F)),
			};
			Primitives::drawInstanced(edged, crossing.data(), static_cast<uint32_t>(crossing.size()), camera);
			Primitives::drawText({.text = "translucent, crossing", .position = {930.0F, 520.0F}, .color = kLabel});
			Primitives::PopTransform();
		}

	  private:
		cedar::InstancedMeshHandle edged;
		cedar::InstancedMeshHandle hard;
		cedar::InstancedMeshHandle faded;
	};

} // namespace

namespace sandbox {
	const SceneInfo kMeshEdgeScene{.name = kSceneName, .make = makeScene<MeshEdgeScene>};
} // namespace sandbox
