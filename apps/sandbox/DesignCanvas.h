#pragma once

// The drawing scenes (polygon, arc, polyline, blend) are laid out on a fixed design canvas scaled to
// the window, so one scene fits a laptop window and fills a large one.

#include <cedar/primitives/Primitives.h>

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>

namespace sandbox {

	// The transform that fits a `width` x `height` canvas into the logical window, centred, keeping its
	// aspect.
	inline cedar::Mat4 designCanvas(float width, float height) {
		int windowWidth = 0;
		int windowHeight = 0;
		cedar::Primitives::getLogicalViewport(windowWidth, windowHeight);
		const float		  w = static_cast<float>(windowWidth);
		const float		  h = static_cast<float>(windowHeight);
		const float		  scale = std::min(w / width, h / height);
		const cedar::Mat4 centred =
			glm::translate(cedar::Mat4(1.0F), cedar::Vec3((w - (width * scale)) * 0.5F, (h - (height * scale)) * 0.5F, 0.0F));
		return glm::scale(centred, cedar::Vec3(scale, scale, 1.0F));
	}

} // namespace sandbox
