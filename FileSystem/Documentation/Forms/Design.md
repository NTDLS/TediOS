# How forms work

Several applications display forms on one screen. They can be moved, resized, overlapped, minimized and maximized. This page is about what is underneath, for
changing it. Writing an application does not need it.

There are three layers:

1. **Desktops in the kernel** (`Source/Apps/Kernel/Source/Desktop`). The kernel owns the screen and the input. It keeps the pixels of every window,
   puts them together on the screen, and sends the mouse and the keys to the right window. It draws nothing of its own but the background color and the
   mouse pointer.
2. **[Window and Desktop](../API/Desktop.md)** in the API: thin classes around the system calls.
3. **The Forms library** (`Source/Common/Forms`). Forms and controls draw themselves, also the title bar and the frame of a form.

`desktop` is an ordinary application made with the Forms library.

## Desktops

- A desktop belongs to the console of the process that made it, normally Desktop. That console is in graphics mode until the process exits.
- **An application is on the desktop of the application that started it.** Applications that Desktop starts are on it. An application
  with forms that was started elsewhere, like by the scheduler, joins the desktop that runs. A
  application on a desktop still has a text console, where `printf()` goes.
- **Only Desktop makes one**, with `Application::CreateDesktop()`. When none runs, another application with forms says to start it from Desktop, and ends.
  Without a taskbar there would be no way to bring back a minimized window, and every desktop costs a few copies of the screen in memory. `wintest`
  makes one itself, to test the kernel.
- When its owner ends, the desktop closes. The applications on it are terminated, and the console goes back to text.
- On the console of a desktop, keys and the mouse belong to the desktop. `SYS_KBD_GETKEY`, `SYS_MOUSE_GETEVENT` and `SYS_GRAPHICS_*` wait there, as if
  the console were in the background. Alt+F1 still goes to the shell.
- **Ctrl+C goes to the application of the active window**, or to the owner if no window is active. The forms make a key of it, for Copy. An application without the library stops.
- **The work area** is what a maximized window gets. Its owner sets it with `SYS_DESKTOP_SETWORKAREA`: Desktop leaves out its taskbar.
- **The owner can change the size** with `SYS_DESKTOP_SETSIZE`, while the applications run. The kernel leaves the windows where they are, and tells each one with
  `WINDOWEVENT_SCREENSIZE`. Its form moves back onto the screen itself.

## Windows

- The application draws all of a window. **The application and the kernel share its pixels**: `SYS_WINDOW_GETPIXELS` says where they are, and
  `SYS_WINDOW_DRAW` displays a part of them. So nothing is copied between the two, and the kernel can display the window again without asking.
- Because of that, another window that moves can display a window that is half drawn. It is right again when its application calls `SYS_WINDOW_DRAW`.
  Applications that draw slowly make their picture somewhere else first, like [GameView](../Libraries/Game.md#gameview) does.
- The pixels move when the window gets a new size. They belong to the address space of the process, and are freed with it.
- A new window is hidden, so that it can be drawn first. After a new size, the window appears in that size when it is drawn.
- Maximized is only a state for the kernel. The application changes the size.
- **Layers**, from the bottom: `WINDOW_BOTTOM`, normal, `WINDOW_TOPMOST`. Activating a window puts it on top of its layer.
- The owner of the desktop can also activate a window and change its state. The application of the window then gets `WINDOWEVENT_STATE`.

## Input

- A thread in the kernel reads keys and the mouse while a desktop is in front.
- **The mouse** goes to the highest window under the pointer. The one that a button is pressed on gets everything until all buttons are released, also
  outside of it. Pressing also activates it. Pressing on the empty desktop deactivates the active window, which closes menus.
- **Keys** go to the active window.
- A mouse event has its position in the window and on the screen. The window may have moved since the event, so dragging a form uses the second one.

## Events

- Every application has one queue for all of its windows, and waits with `SYS_WINDOW_WAITEVENT`. The timeout is for timers. Nothing polls.
- A queue holds 64 events (`MAX_EVENTS`). Movements of the mouse in a row become one, and then the oldest ones are dropped.

## On the screen

- The desktop keeps an image of the whole screen, and copies to it only what can be seen: of each window the parts that no window above it covers. So
  each pixel is written once, and an application that draws in a window behind others costs little (`DrawVisible()` in `Desktops.cpp`).
- When a window moves, opens or closes, its area is made again. When an application draws, only the visible parts of its own window change. What changed is
  copied to the screen, if the desktop is in front.
- None of this waits, so it needs no locks, see [Scheduler](../Kernel/Scheduler-Design.md).

## In the library

- **`Application::Run()`** draws what was invalidated, waits for an event, gives it to the form with that window, and runs the timers. `ShowDialog()` is the
  same loop, until the dialog is closed.
- **Drawing**: every form has the pixels of its window. `Invalidate()` adds a rectangle to what has to be drawn. Before the next event, the form
  draws that rectangle: itself, then its children from the first to the last. A `Painter` has the place of the control and the part that may change.
  Then the rectangle goes to the kernel. A form remembers up to 8 rectangles, so two changes far from each other do not draw what is between them.
  Rectangles become one when that costs no more pixels, or when there are too many.
- **Events go before timers.** After an event, those that wait already are handled first, up to 16 in a row. So an application with a timer that
  is always due, like a game on a slow computer, still reacts to keys and the mouse.
- **Menus and drop down lists** are forms of their own, with `WINDOW_TOPMOST`. The first menu is active and gets the keys, and passes them to its submenu.
- **A parent does not own its children.** A control leaves its parent when it is destroyed, so members are destroyed in any order.
- **Ctrl+C as a key**: unless `SetExitOnCtrlC(true)` was called, the library turns it into a `KEY_C` for the active form.

## Consoles in a window

[ConsoleView](../Controls/ConsoleView.md) starts an application with `SYS_CONSOLE_START`, which makes this application the host of its console. The kernel gives the
host the text, also the last 500 lines that scrolled off, and takes keys from it. After a change it sends one `WINDOWEVENT_CONSOLE`, and the next one only
after the host has looked. The applications on that console do not notice. One that starts graphics gets the whole screen until it stops.

## Applications with windows

They use the library `FORMS.BXL`, which is how others know it (`IsWindowApplication()`). The shell does not wait for them when it is on a
desktop.

## What is missing

- The caret in text boxes does not blink.
- Dragging stays inside one application, and the [clipboard](../API/Clipboard.md) only has text and files.
- There is one font, and no scaling for screens with small pixels.
- The mouse pointer always looks the same.
