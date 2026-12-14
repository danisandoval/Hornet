// The game window and the player's pads: a resizable SDL3 window (D0004), the keyboard and SDL gamepads mapped to
// the Saturn standard pad (sat::Machine::pad layout). SDL stays in the .cpp. Pacing is the presenter's
// (app/presenter.h).
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace spe::app {

class HostWindow {
public:
    virtual ~HostWindow() = default;
    // Opens a window with a client area of `width` x `height`, or borderless full screen at the desktop's size;
    // null and `error` set on failure. `hidden`: never shown (`play`'s scripted checks).
    static std::unique_ptr<HostWindow> create(const std::string& title, int width, int height, bool fullscreen,
                                              std::string& error, bool hidden = false);
    // The HWND, for the renderer.
    virtual void* handle() const = 0;
    // The client area in pixels now (the renderer's output size).
    virtual void size_in_pixels(int& width, int& height) const = 0;
    // Handles pending window messages; false once the window was closed (or Escape pressed).
    virtual bool pump() = 0;
    // Pad words for ports 1 and 2. Port 1: keyboard (arrows, Enter = Start, Z X C = A B C, A S D = X Y Z, Q W = L R;
    // in Daytona's TYPE A: C accelerates, X brakes, Up / Down shift, Q / W the view) or the first gamepad plugged in;
    // port 2: the second gamepad. Gamepad (host_window.cpp, gamepad_word): right trigger = C (accelerate), left
    // trigger = B (brake), shoulders = Up / Down (gears), south / east = A / B, west / north = L / R (view), d-pad,
    // left stick = Left / Right, stick clicks = X / Y, Share = Z, Start.
    virtual std::array<std::uint16_t, 2> pads() const = 0;
    // The left stick's X of the gamepad on each port (SDL's -32768..32767, right positive; 0 without one).
    virtual std::array<std::int16_t, 2> sticks() const = 0;
    // The refresh rate of the display the window is on, in Hz, as its current mode says (0 when unknown).
    virtual double refresh_hz() const = 0;

    // The settings menu (D0006). take_menu_toggle: F1 or a pad's Back / View button was pressed since the last call.
    // In menu mode Escape no longer closes the game: take_menu_back says it was pressed.
    virtual bool take_menu_toggle() = 0;
    virtual void set_menu_mode(bool on) = 0;
    virtual bool take_menu_back() = 0;
    // Borderless full screen at the desktop's size, or the window at `width` x `height` (client pixels).
    virtual void set_fullscreen(bool on) = 0;
    virtual void set_window_size(int width, int height) = 0;
};

// Starts the program again with `args` (args[0] the program), detached (the settings menu's RESTART, D0006); false when
// it cannot.
bool host_start_again(const std::vector<std::string>& args);

// Sleeps about `ns` nanoseconds with the host's high-resolution timer (SDL3; the steady present, D0005): it may wake up
// to a fraction of a millisecond late, so callers stop short and spin the rest.
void host_sleep_ns(std::int64_t ns);

// Raises the calling thread's scheduling priority (SDL3's high priority): the presenter's thread, so that its sleeps end
// on time when other threads are busy (the steady present). False when the system refuses.
bool host_raise_thread_priority();

}  // namespace spe::app
