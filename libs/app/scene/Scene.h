#pragma once

// A scene is one screen of a game on the App's scene stack. Only the top scene gets events, fixed
// ticks and update; the scenes under it keep rendering from the topmost opaque one up. Every call
// the App makes into a scene is wrapped: an exception is logged and the frame goes on.
//
// Each scene has its own ui context (docs/ui-design.md, "Services and input routing"), made the first
// time ui() is called, with its roots the window's logical size. A scene mounts its roots in onEnter;
// the App updates the context after the scene's update, lays it out every frame the scene renders,
// draws it after the scene's render() behind a sort barrier, so the scene's keys and ui's never
// interleave, resizes it with the window and the App's ui scale before onResize (a setUiScale that
// changes the canvas is a resize too), and destroys it, unmounting everything, once onExit has run.

#include <cedar/CoordinateSystem/CoordinateSystem.h>
#include <sitka/Context.h>
#include <sitka/input/InputTypes.h>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

namespace app {

	class App;
	class SceneStack;

	namespace detail {
		// A finished scene's result on its way to the callback its pusher gave.
		struct ResultBox {
			virtual ~ResultBox() = default;
		};

		template <typename R>
		struct TypedResultBox final : ResultBox {
			explicit TypedResultBox(R&& result)
				: value(std::move(result)) {}
			R value;
		};
	} // namespace detail

	// What a fixed tick reads, and all a deterministic sim may: the scene's own tick count since its
	// onEnter, from 0, the step in seconds, and the tick reader's snapshot. No clock.
	struct TickContext {
		std::uint64_t				tick;
		double						step;
		const sitka::InputSnapshot& input;
	};

	// What update reads: the frame's real delta in seconds, at most FrameConfig::maxFrameDelta, and the
	// frame reader's snapshot. The frame reader isn't dropped when the top scene changes, as the tick
	// reader is, so a scene's first update still sees the press that put it on top, as worldsim's polled
	// input does; a scene that should ignore that press reacts in fixedUpdate or to events.
	struct FrameContext {
		double						dt;
		const sitka::InputSnapshot& input;
	};

	class Scene {
	  public:
		Scene() = default;
		virtual ~Scene() = default;

		Scene(const Scene&) = delete;
		Scene& operator=(const Scene&) = delete;
		Scene(Scene&&) = delete;
		Scene& operator=(Scene&&) = delete;

		virtual const char* name() const = 0;
		virtual void		onEnter(App& /*app*/) {}
		virtual void		onExit() {}
		virtual void		onCovered() {}	 // another scene was pushed over this one
		virtual void		onUncovered() {} // on top again; a result, if any, has already been delivered
		virtual bool		handleEvent(const sitka::InputEvent& /*event*/) { return false; }
		virtual void		fixedUpdate(const TickContext& /*tick*/) {}
		virtual void		update(const FrameContext& /*frame*/) {}
		virtual void		render(float alpha) = 0; // alpha into the current fixed step, 0 to 1
		// Also inside any setUiScale that changes the canvas, this scene's own onEnter, onExit and control
		// handlers included, so it has to be safe before onEnter has built and after onExit has begun tearing down.
		// It never sets the ui scale itself.
		virtual void onResize(const cedar::Viewport& /*viewport*/) {}
		virtual bool opaque() const { return true; } // false: the scenes below keep rendering (a pause menu over the arena)
		// True: this scene's ui lays out in AppConfig::uiScale's frame, its roots and overlays against the
		// frame and ui().background() against the window. Read when the ui is made and when the scene enters.
		virtual bool		framed() const { return false; }
		virtual std::string exportState() const { return {}; } // JSON for /api/state?what=scene; only the dev server calls it

		// This scene's ui context, made on first use. From onEnter on; a scene's constructor runs before
		// it is on the stack, so one made there is sized when the scene enters.
		sitka::Context& ui();
		// Whether ui() has been asked for; a scene that never does has no ui to lay out, lint or draw.
		[[nodiscard]] bool hasUi() const { return uiContext != nullptr; }
		// ui().root(): the scene's first root.
		sitka::Ref<sitka::Component> root();

	  private:
		friend class SceneStack;
		template <typename A, typename R>
		friend class TypedScene;

		void finishWith(std::unique_ptr<detail::ResultBox> result);

		SceneStack*						stack = nullptr;
		std::uint64_t					stackId = 0; // which stack entry this is, never reused
		std::unique_ptr<sitka::Context> uiContext;
	};

	struct NoArgs {};
	struct NoResult {};

	// A scene with typed arguments and a typed result. A scene with Args takes them in its constructor;
	// a NoArgs scene is built as S().
	template <typename A = NoArgs, typename R = NoResult>
	class TypedScene : public Scene {
	  public:
		using Args = A;
		using Result = R;

	  protected:
		// Pop this scene and hand `result` to the callback whoever pushed it gave, before the scene under
		// it is uncovered. Applies with the frame's other scene changes; a scene that isn't the top one
		// by then is left where it is, and its result dropped, logged.
		void finish(R result) { finishWith(std::make_unique<detail::TypedResultBox<R>>(std::move(result))); }
	};

} // namespace app
