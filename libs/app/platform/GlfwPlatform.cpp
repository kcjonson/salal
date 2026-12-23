// The native platform over GLFW: one window with a GL 3.3 core context, its framebuffer size, focus
// and close, the keyboard, the mouse and gamepads, key labels, the clipboard, and present with vsync.
// GLFW and GL stay in this file and in GlfwInput.cpp, which turns GLFW's values into events.

#include "platform/EventRelay.h"
#include "platform/Gamepads.h"
#include "platform/GlfwInput.h"
#include "platform/Platform.h"

#include <cedar/backend/gl/GLBackend.h>
#include <cedar/utils/Log.h>

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#endif

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>

namespace app {

	namespace {

		class GlfwPlatform;

		// GLFW is process-wide: a second platform's glfwTerminate would take the first one's window with
		// it, and the joystick callback has no window to find the platform through.
		GlfwPlatform* g_glfwPlatform = nullptr; // NOLINT(cppcoreguidelines-avoid-non-const-global-variables)

		class GlfwClock final : public Clock {
		  public:
			double now() const override { return glfwGetTime(); }
		};

		// An empty clipboard, or one holding no text, is normal, though GLFW reports it as an error.
		void errorCallback(int error, const char* description) {
			if (error == GLFW_FORMAT_UNAVAILABLE) {
				LOG_DEBUG(Engine, "GLFW (%d): %s", error, description);
				return;
			}
			LOG_ERROR(Engine, "GLFW Error (%d): %s", error, description);
		}

		cedar::Viewport viewportOf(GLFWwindow* window) {
			cedar::Viewport viewport;
			glfwGetWindowSize(window, &viewport.logicalWidth, &viewport.logicalHeight);
			glfwGetFramebufferSize(window, &viewport.framebufferWidth, &viewport.framebufferHeight);
			return viewport;
		}

		// A windowed window's place and size, in screen coordinates.
		struct WindowRect {
			int x = 0;
			int y = 0;
			int width = 0;
			int height = 0;
		};

		struct Extent {
			int width = 0;
			int height = 0;
		};

		// The connected monitor at `index`, in glfwGetMonitors' order; null, logged, for one that isn't.
		GLFWmonitor* monitorAt(int index) {
			int					monitorCount = 0;
			GLFWmonitor** const monitors = glfwGetMonitors(&monitorCount);
			if (index >= 0 && index < monitorCount) {
				return monitors[index]; // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
			}
			LOG_WARNING(Engine, "Fullscreen monitor %d isn't connected (%d are)", index, monitorCount);
			return nullptr;
		}

		// The work area of the monitor holding the point, the primary's when none does.
		WindowRect workAreaAt(int x, int y) {
			int					monitorCount = 0;
			GLFWmonitor** const monitors = glfwGetMonitors(&monitorCount);
			WindowRect			area;
			for (int i = 0; i < monitorCount; ++i) {
				glfwGetMonitorWorkarea(
					monitors[i], &area.x, &area.y, &area.width, &area.height
				); // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
				if (x >= area.x && x < area.x + area.width && y >= area.y && y < area.y + area.height) {
					return area;
				}
			}
			if (GLFWmonitor* primary = glfwGetPrimaryMonitor(); primary != nullptr) {
				glfwGetMonitorWorkarea(primary, &area.x, &area.y, &area.width, &area.height);
			}
			return area;
		}

		class GlfwPlatform final : public Platform {
		  public:
			// `fullscreenOn` is the monitor the window was made fullscreen on, `windowedRect` where it
			// goes when it leaves fullscreen until it has been windowed itself, `vsync` the swap
			// interval the context was given, `minimumPixels` the WindowConfig's minimum size, and
			// `inBackground` its background.
			GlfwPlatform(
				GLFWwindow*		   glfwWindow,
				std::optional<int> fullscreenOn,
				WindowRect		   windowedRect,
				bool			   vsync,
				Extent			   minimumPixels,
				bool			   inBackground
			)
				: window(glfwWindow),
				  hasFocus(glfwGetWindowAttrib(glfwWindow, GLFW_FOCUSED) == GLFW_TRUE),
				  fullscreenIndex(fullscreenOn),
				  windowed(windowedRect),
				  swapInterval(vsync),
				  minimum(minimumPixels),
				  background(inBackground) {
				g_glfwPlatform = this;
				glfwSetWindowUserPointer(window, this);
				glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
				glfwSetWindowFocusCallback(window, focusCallback);
				glfwSetKeyCallback(window, keyCallback);
				glfwSetCharCallback(window, charCallback);
				glfwSetCursorPosCallback(window, cursorPosCallback);
				glfwSetCursorEnterCallback(window, cursorEnterCallback);
				glfwSetMouseButtonCallback(window, mouseButtonCallback);
				glfwSetScrollCallback(window, scrollCallback);
				glfwSetJoystickCallback(joystickCallback);

				applyMinimum();
				logWindow();
				refreshCursor();
				const bool hovered = glfwGetWindowAttrib(window, GLFW_HOVERED) == GLFW_TRUE;
				for (const sitka::InputEvent& event : glfw::cursorAtOpen(hovered, cursor.x, cursor.y, glfwClock.now())) {
					relay.inputEvent(event);
				}

				// glfwInit found the pads already plugged in, before there was a callback to hear of them.
				for (int jid = 0; jid < sitka::kMaxRealGamepads; ++jid) {
					joystickConnected(jid);
				}
			}

			~GlfwPlatform() override {
				glfwSetJoystickCallback(nullptr);
				for (GLFWcursor* made : cursors) {
					if (made != nullptr) {
						glfwDestroyCursor(made);
					}
				}
				glfwDestroyWindow(window);
				glfwTerminate();
				g_glfwPlatform = nullptr;
			}

			GlfwPlatform(const GlfwPlatform&) = delete;
			GlfwPlatform& operator=(const GlfwPlatform&) = delete;
			GlfwPlatform(GlfwPlatform&&) = delete;
			GlfwPlatform& operator=(GlfwPlatform&&) = delete;

			const Clock& clock() const override { return glfwClock; }

			cedar::Viewport viewport() const override { return viewportOf(window); }

			std::unique_ptr<cedar::backend::Backend> createBackend() override {
				std::unique_ptr<cedar::backend::gl::GLBackend> backend = cedar::backend::gl::GLBackend::create();
				if (backend == nullptr) {
					return nullptr;
				}
				LOG_INFO(Renderer, "OpenGL Version: %s", reinterpret_cast<const char*>(glGetString(GL_VERSION)));
				LOG_INFO(Renderer, "GLSL Version: %s", reinterpret_cast<const char*>(glGetString(GL_SHADING_LANGUAGE_VERSION)));
				return backend;
			}

			// Callbacks fire inside glfwPollEvents, and a pad found gone while sampling disconnects inside
			// glfwGetGamepadState, so both run with the listener attached.
			void pollEvents(PlatformEvents& events) override {
				relay.attach(events);
				glfwPollEvents();
				const double now = glfwClock.now();
				for (std::uint8_t pad = 0; pad < sitka::kMaxRealGamepads; ++pad) {
					GLFWgamepadstate state;
					if (gamepads.connected(pad) && glfwGetGamepadState(pad, &state) == GLFW_TRUE) {
						gamepads.sample(pad, glfw::gamepadSample(state.buttons, state.axes, triggersSeen[pad]), now, relay);
					}
				}
				relay.detach();
			}

			bool focused() const override { return hasFocus; }
			bool closeRequested() const override { return glfwWindowShouldClose(window) == GLFW_TRUE; }
			void present() override { glfwSwapBuffers(window); }
			void setVsync(bool enabled) override {
				glfwSwapInterval(enabled ? 1 : 0);
				swapInterval = enabled;
			}
			bool vsync() const override { return swapInterval; }

			// glfwSetWindowMonitor resizes the window inside the call on Windows and macOS, outside any
			// poll, so the framebuffer callback's resize is held by the relay, in order, for the next one.
			void setFullscreen(std::optional<int> monitor) override {
				GLFWmonitor* const target = monitor ? monitorAt(*monitor) : nullptr;
				if (monitor && target == nullptr) {
					return; // logged; the window stays as it is
				}
				if (monitor && background) {
					LOG_INFO(Engine, "Window: a background window stays windowed, fullscreen on monitor %d not applied", *monitor);
					return;
				}
				const std::optional<int> index = monitor;
				if (index == fullscreenIndex) {
					return;
				}
				const std::optional<int> previous = fullscreenIndex;
				if (target != nullptr) {
					const GLFWvidmode* mode = glfwGetVideoMode(target);
					if (mode == nullptr) {
						LOG_ERROR(Engine, "Monitor %d has no video mode; the window stays as it is", *index);
						return;
					}
					if (!previous) {
						glfwGetWindowPos(window, &windowed.x, &windowed.y);
						glfwGetWindowSize(window, &windowed.width, &windowed.height);
					}
					// Set before the call, whose callbacks can reach a listener inside it.
					fullscreenIndex = index;
					glfwSetWindowMonitor(window, target, 0, 0, mode->width, mode->height, mode->refreshRate);
					LOG_INFO(Engine, "Window: fullscreen %dx%d on monitor %d", mode->width, mode->height, *index);
				} else {
					fullscreenIndex = std::nullopt;
					glfwSetWindowMonitor(window, nullptr, windowed.x, windowed.y, windowed.width, windowed.height, 0);
					LOG_INFO(Engine, "Window: windowed %dx%d", windowed.width, windowed.height);
				}
				refreshCursor();
			}

			std::optional<int> fullscreenMonitor() const override { return fullscreenIndex; }

			void setWindowSize(int width, int height) override {
				if (width < 1 || height < 1) {
					LOG_WARNING(Engine, "A window size of %dx%d refused", width, height);
					return;
				}
				if (fullscreenIndex) {
					windowed = onWorkArea({.x = windowed.x, .y = windowed.y, .width = width, .height = height}, {}, minimumOnScreen);
					return;
				}
				Frame frame;
				glfwGetWindowFrameSize(window, &frame.left, &frame.top, &frame.right, &frame.bottom);
				glfwGetWindowPos(window, &windowed.x, &windowed.y);
				windowed = onWorkArea({.x = windowed.x, .y = windowed.y, .width = width, .height = height}, frame, minimumOnScreen);
				glfwSetWindowSize(window, windowed.width, windowed.height);
				glfwSetWindowPos(window, windowed.x, windowed.y);
			}

			std::optional<std::string> keyLabel(sitka::Key key) const override {
				// A key this keyboard lacks has no scancode, and glfwGetKeyName raises an error for it.
				const int glfwKey = glfw::toGlfwKey(key);
				if (glfwKey == GLFW_KEY_UNKNOWN || glfwGetKeyScancode(glfwKey) < 0) {
					return std::nullopt;
				}
				const char* label = glfwGetKeyName(glfwKey, 0);
				if (label == nullptr) {
					return std::nullopt;
				}
				return std::string(label);
			}

			std::string clipboardText() const override {
				const char* text = glfwGetClipboardString(window);
				return text == nullptr ? std::string() : std::string(text);
			}

			void setClipboardText(const std::string& text) override { glfwSetClipboardString(window, text.c_str()); }

			// Each shape made the first time it's asked for; the default is GLFW's own arrow.
			void setCursor(sitka::Cursor cursor) override {
				const auto index = static_cast<std::size_t>(cursor);
				if (cursor != sitka::Cursor::Default && cursors.at(index) == nullptr) {
					cursors.at(index) = glfwCreateStandardCursor(shapeOf(cursor));
				}
				glfwSetCursor(window, cursors.at(index));
			}

		  private:
			// The window's decoration, in screen coordinates.
			struct Frame {
				int left = 0;
				int top = 0;
				int right = 0;
				int bottom = 0;
			};

			static GlfwPlatform& from(GLFWwindow* window) { return *static_cast<GlfwPlatform*>(glfwGetWindowUserPointer(window)); }

			static int shapeOf(sitka::Cursor cursor) {
				switch (cursor) {
					case sitka::Cursor::Pointer:
						return GLFW_POINTING_HAND_CURSOR;
					case sitka::Cursor::Text:
						return GLFW_IBEAM_CURSOR;
					case sitka::Cursor::Crosshair:
						return GLFW_CROSSHAIR_CURSOR;
					case sitka::Cursor::ResizeHorizontal:
						return GLFW_RESIZE_EW_CURSOR;
					case sitka::Cursor::ResizeVertical:
						return GLFW_RESIZE_NS_CURSOR;
					case sitka::Cursor::NotAllowed:
						return GLFW_NOT_ALLOWED_CURSOR;
					case sitka::Cursor::Default:
						break;
				}
				return GLFW_ARROW_CURSOR;
			}

			// A minimized window reports 0x0, which the App ignores; GL keeps the viewport it had.
			// A resize can move the content under a still cursor, so its cached position is read again.
			static void framebufferSizeCallback(GLFWwindow* window, int width, int height) {
				if (width > 0 && height > 0) {
					glViewport(0, 0, width, height);
				}
				GlfwPlatform& platform = from(window);
				platform.applyMinimum();
				platform.refreshCursor();
				platform.relay.framebufferResized(viewportOf(window));
			}

			static void focusCallback(GLFWwindow* window, int focused) {
				GlfwPlatform& platform = from(window);
				platform.hasFocus = focused == GLFW_TRUE;
				if (platform.hasFocus) {
					platform.refreshCursor();
				}
				platform.relay.inputEvent({
					.type = platform.hasFocus ? sitka::InputEvent::Type::FocusGained : sitka::InputEvent::Type::FocusLost,
					.time = platform.glfwClock.now(),
				});
			}

			static void keyCallback(GLFWwindow* window, int key, int /*scancode*/, int action, int mods) {
				GlfwPlatform& platform = from(window);
				platform.relay.inputEvent(glfw::keyEvent(key, action, mods, platform.glfwClock.now()));
			}

			static void charCallback(GLFWwindow* window, unsigned int codepoint) {
				GlfwPlatform& platform = from(window);
				platform.relay.inputEvent(glfw::charEvent(codepoint, platform.glfwClock.now()));
			}

			// The last position is what button and scroll events carry, in order with the moves.
			static void cursorPosCallback(GLFWwindow* window, double x, double y) {
				GlfwPlatform&			platform = from(window);
				const sitka::InputEvent event = glfw::cursorPosEvent(x, y, platform.glfwClock.now());
				platform.cursor = event.position;
				platform.relay.inputEvent(event);
			}

			static void cursorEnterCallback(GLFWwindow* window, int entered) {
				GlfwPlatform& platform = from(window);
				platform.relay.inputEvent(glfw::cursorEnterEvent(entered, platform.glfwClock.now()));
			}

			static void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods) {
				GlfwPlatform& platform = from(window);
				platform.relay.inputEvent(glfw::mouseButtonEvent(button, action, mods, platform.cursor, platform.glfwClock.now()));
			}

			static void scrollCallback(GLFWwindow* window, double x, double y) {
				GlfwPlatform& platform = from(window);
				const int	  mods = glfw::heldMods([window](int glfwKey) { return glfwGetKey(window, glfwKey) == GLFW_PRESS; });
				platform.relay.inputEvent(glfw::scrollEvent(x, y, mods, platform.cursor, platform.glfwClock.now()));
			}

			static void joystickCallback(int jid, int event) {
				if (g_glfwPlatform == nullptr || jid < 0 || jid >= sitka::kMaxRealGamepads) {
					return;
				}
				if (event == GLFW_CONNECTED) {
					g_glfwPlatform->joystickConnected(jid);
				} else if (event == GLFW_DISCONNECTED) {
					g_glfwPlatform->triggersSeen[static_cast<std::size_t>(jid)] = {};
					g_glfwPlatform->gamepads.disconnect(
						static_cast<std::uint8_t>(jid), g_glfwPlatform->glfwClock.now(), g_glfwPlatform->relay
					);
				}
			}

			// The rect, frame included, shrunk to fit the work area of the monitor its centre is on, though
			// never under `least`, and moved onto it, so a size saved on a bigger monitor doesn't open half
			// off screen.
			static WindowRect onWorkArea(WindowRect rect, Frame frame, Extent least) {
				const int		 leastWidth = std::max(1, least.width);
				const int		 leastHeight = std::max(1, least.height);
				const WindowRect area = workAreaAt(rect.x + (rect.width / 2), rect.y + (rect.height / 2));
				if (area.width <= 0 || area.height <= 0) {
					rect.width = std::max(rect.width, leastWidth);
					rect.height = std::max(rect.height, leastHeight);
					return rect;
				}
				rect.width = std::clamp(rect.width, leastWidth, std::max(leastWidth, area.width - frame.left - frame.right));
				rect.height = std::clamp(rect.height, leastHeight, std::max(leastHeight, area.height - frame.top - frame.bottom));
				rect.x =
					std::clamp(rect.x, area.x + frame.left, std::max(area.x + frame.left, area.x + area.width - frame.right - rect.width));
				rect.y =
					std::clamp(rect.y, area.y + frame.top, std::max(area.y + frame.top, area.y + area.height - frame.bottom - rect.height));
				return rect;
			}

			// The minimum is in framebuffer pixels and GLFW's limits in screen coordinates, so it's converted
			// at the window's pixel ratio, rounded up, and again whenever the ratio changes (a window moved
			// between a Retina display and one that isn't). A window under it grows to it, and so does the
			// size fullscreen returns to.
			void applyMinimum() {
				if (minimum.width <= 0 && minimum.height <= 0) {
					return;
				}
				const cedar::Viewport now = viewportOf(window);
				if (now.logicalWidth <= 0 || now.logicalHeight <= 0 || now.framebufferWidth <= 0 || now.framebufferHeight <= 0) {
					return; // minimized
				}
				const Extent onScreen{
					.width = ((minimum.width * now.logicalWidth) + now.framebufferWidth - 1) / now.framebufferWidth,
					.height = ((minimum.height * now.logicalHeight) + now.framebufferHeight - 1) / now.framebufferHeight,
				};
				if (onScreen.width == minimumOnScreen.width && onScreen.height == minimumOnScreen.height) {
					return;
				}
				minimumOnScreen = onScreen;
				// GLFW holds a minimum only when it has both axes, so the one not asked for is 1.
				const bool any = onScreen.width > 0 || onScreen.height > 0;
				glfwSetWindowSizeLimits(
					window,
					any ? std::max(onScreen.width, 1) : GLFW_DONT_CARE,
					any ? std::max(onScreen.height, 1) : GLFW_DONT_CARE,
					GLFW_DONT_CARE,
					GLFW_DONT_CARE
				);
				if (fullscreenIndex) {
					windowed.width = std::max(windowed.width, onScreen.width);
					windowed.height = std::max(windowed.height, onScreen.height);
				} else if (now.logicalWidth < onScreen.width || now.logicalHeight < onScreen.height) {
					setWindowSize(std::max(now.logicalWidth, onScreen.width), std::max(now.logicalHeight, onScreen.height));
				}
			}

			// The display scale is logged because nothing reads it: the ui's scale follows the framebuffer,
			// which is the monitor's own pixels at any display scale (the process is per-monitor DPI aware
			// on Windows, by GLFW at init and by the game's manifest, salal_windows_manifest).
			void logWindow() const {
				[[maybe_unused]] const cedar::Viewport now = viewportOf(window);
				[[maybe_unused]] float				   scaleX = 1.0F;
				[[maybe_unused]] float				   scaleY = 1.0F;
				glfwGetWindowContentScale(window, &scaleX, &scaleY);
				LOG_INFO(
					Engine,
					"Window: %dx%d, framebuffer %dx%d, display scale %.0f%%",
					now.logicalWidth,
					now.logicalHeight,
					now.framebufferWidth,
					now.framebufferHeight,
					static_cast<double>(scaleX) * 100.0
				);
			}

			// Where the cursor is now, for button and scroll events until the next move reports it.
			void refreshCursor() {
				double x = 0.0;
				double y = 0.0;
				glfwGetCursorPos(window, &x, &y);
				cursor = {static_cast<float>(x), static_cast<float>(y)};
			}

			// Only a joystick with a gamepad mapping, from GLFW's built-in SDL database, is a gamepad.
			void joystickConnected(int jid) {
				if (glfwJoystickIsGamepad(jid) != GLFW_TRUE) {
					if (glfwJoystickPresent(jid) == GLFW_TRUE) {
						[[maybe_unused]] const char* name = glfwGetJoystickName(jid);
						LOG_INFO(Engine, "Joystick %d (%s) has no gamepad mapping; not a gamepad", jid, name != nullptr ? name : "unnamed");
					}
					return;
				}
				const char* name = glfwGetGamepadName(jid);
				const char* guid = glfwGetJoystickGUID(jid);
				gamepads.connect(
					{.id = padId(static_cast<std::uint8_t>(jid)),
					 .name = name != nullptr ? name : "",
					 .modelGuid = guid != nullptr ? guid : ""},
					glfwClock.now(),
					relay
				);
			}

			GLFWwindow*																		 window;
			std::array<GLFWcursor*, static_cast<std::size_t>(sitka::Cursor::NotAllowed) + 1> cursors{}; // made as asked for
			GlfwClock																		 glfwClock;
			bool																			 hasFocus;
			std::optional<int>																 fullscreenIndex;
			WindowRect																		 windowed;
			bool																			 swapInterval;
			Extent																			 minimum; // framebuffer pixels; 0 for none
			Extent													minimumOnScreen;				  // as GLFW's limits have it now
			bool													background;
			glm::vec2												cursor{};
			EventRelay												relay;
			GamepadTracker											gamepads;
			std::array<glfw::TriggersSeen, sitka::kMaxRealGamepads> triggersSeen{};
		};

		// sizePercent of the primary monitor's work area, centred in it. Null, logged, with no monitor or
		// video mode to size it by.
		std::optional<WindowRect> windowedRect(float sizePercent) {
			GLFWmonitor* primary = glfwGetPrimaryMonitor();
			if (primary == nullptr) {
				LOG_ERROR(Engine, "No primary monitor to size the window by");
				return std::nullopt;
			}
			int areaX = 0;
			int areaY = 0;
			int areaWidth = 0;
			int areaHeight = 0;
			glfwGetMonitorWorkarea(primary, &areaX, &areaY, &areaWidth, &areaHeight);
			if (areaWidth <= 0 || areaHeight <= 0) {
				const GLFWvidmode* mode = glfwGetVideoMode(primary);
				if (mode == nullptr) {
					LOG_ERROR(Engine, "The primary monitor has no work area or video mode to size the window by");
					return std::nullopt;
				}
				areaWidth = mode->width;
				areaHeight = mode->height;
			}
			const int width = static_cast<int>(static_cast<float>(areaWidth) * sizePercent);
			const int height = static_cast<int>(static_cast<float>(areaHeight) * sizePercent);
			LOG_INFO(Engine, "Work area: %dx%d", areaWidth, areaHeight);
			return WindowRect{
				.x = areaX + ((areaWidth - width) / 2), .y = areaY + ((areaHeight - height) / 2), .width = width, .height = height
			};
		}

		struct CreatedWindow {
			GLFWwindow* window = nullptr;

			std::optional<int> fullscreenOn;
			WindowRect		   windowed;
		};

		// Shows a window made hidden, under every other window where the window system can be told to
		// (Windows), and without asking for the keyboard everywhere. Made hidden so it is never on top, even
		// for a frame.
		void showInBackground(GLFWwindow* window) {
#ifdef _WIN32
			SetWindowPos(glfwGetWin32Window(window), HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
#else
			glfwShowWindow(window);
#endif
		}

		// The window, windowed at sizePercent of the primary monitor's work area or covering a fullscreen
		// monitor, and where it goes when windowed; a background window is windowed, shown behind the
		// others. No window, logged, with no monitor or video mode to size it by.
		CreatedWindow createWindow(const WindowConfig& config) {
			const std::optional<WindowRect> windowed = windowedRect(config.sizePercent);
			if (!windowed) {
				return {};
			}
			GLFWmonitor* const fullscreen = config.fullscreenMonitor && !config.background ? monitorAt(*config.fullscreenMonitor) : nullptr;
			int				   width = windowed->width;
			int				   height = windowed->height;
			if (fullscreen != nullptr) {
				const GLFWvidmode* mode = glfwGetVideoMode(fullscreen);
				if (mode == nullptr) {
					LOG_ERROR(Engine, "Monitor %d has no video mode", *config.fullscreenMonitor);
					return {};
				}
				width = mode->width;
				height = mode->height;
				LOG_INFO(Engine, "Window: fullscreen %dx%d on monitor %d", width, height, *config.fullscreenMonitor);
			} else {
				LOG_INFO(Engine, "Window: %dx%d (%.0f%% of the work area)", width, height, config.sizePercent * 100.0F);
			}

			glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, config.glVersion.major);
			glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, config.glVersion.minor);
			glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
			glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
			// What a CSS mask is built in (docs/masks.md), its partial coverage in alpha and depth;
			// GLFW's defaults, stated, which the GL backend checks at creation.
			glfwWindowHint(GLFW_STENCIL_BITS, 8);
			glfwWindowHint(GLFW_ALPHA_BITS, 8);
			glfwWindowHint(GLFW_DEPTH_BITS, 24);
			const int shownAtCreate = config.background ? GLFW_FALSE : GLFW_TRUE;
			glfwWindowHint(GLFW_VISIBLE, shownAtCreate);
			glfwWindowHint(GLFW_FOCUSED, shownAtCreate);
			glfwWindowHint(GLFW_FOCUS_ON_SHOW, shownAtCreate);
			GLFWwindow* const window = glfwCreateWindow(width, height, config.title.c_str(), fullscreen, nullptr);
			if (window != nullptr && config.background) {
				showInBackground(window);
				LOG_INFO(Engine, "Window: in the background, behind the other windows and unfocused");
			}
			return {
				.window = window,
				.fullscreenOn = fullscreen != nullptr ? config.fullscreenMonitor : std::nullopt,
				.windowed = *windowed,
			};
		}

	} // namespace

	std::unique_ptr<Platform> createGlfwPlatform(const WindowConfig& config) {
		if (g_glfwPlatform != nullptr) {
			LOG_ERROR(Engine, "createGlfwPlatform: a GLFW platform is alive already, and there is one at a time");
			return nullptr;
		}
		glfwSetErrorCallback(errorCallback);
		if (glfwInit() != GLFW_TRUE) {
			LOG_ERROR(Engine, "Failed to initialize GLFW");
			return nullptr;
		}
		const CreatedWindow created = createWindow(config);
		if (created.window == nullptr) {
			LOG_ERROR(
				Engine, "Failed to create a GLFW window with a GL %d.%d core context", config.glVersion.major, config.glVersion.minor
			);
			glfwTerminate();
			return nullptr;
		}
		LOG_INFO(
			Engine,
			"GL context %d.%d core (asked for %d.%d)",
			glfwGetWindowAttrib(created.window, GLFW_CONTEXT_VERSION_MAJOR),
			glfwGetWindowAttrib(created.window, GLFW_CONTEXT_VERSION_MINOR),
			config.glVersion.major,
			config.glVersion.minor
		);
		glfwMakeContextCurrent(created.window);
		glfwSwapInterval(config.vsync ? 1 : 0);
		return std::make_unique<GlfwPlatform>(
			created.window,
			created.fullscreenOn,
			created.windowed,
			config.vsync,
			Extent{.width = std::max(0, config.minWidth), .height = std::max(0, config.minHeight)},
			config.background
		);
	}

} // namespace app
