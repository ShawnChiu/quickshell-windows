name = "Quickshell.Windows"
description = "Windows-specific Quickshell types"
headers = [
	"idle.hpp",
	"hwnd.hpp",
	"window_rects.hpp",
	"monitor.hpp",
	"blur_behind.hpp",
	"wallpaper_blur.hpp",
	"power.hpp",
	"audio.hpp",
	"media.hpp",
	"notify_icons.hpp",
	"toasts.hpp",
]
-----
Types that give Windows semantics to what the Linux modules do through Wayland, DBus or
PipeWire. Only available in Windows builds of this fork.

## Sharing a config with Linux

Most of a config written for Linux loads unchanged:
- @@Quickshell.PanelWindow reserves screen space through the Win32 AppBar API, the way the
  taskbar does.
- @@Quickshell.Services.UPower, @@Quickshell.Services.Mpris,
  @@Quickshell.Services.SystemTray and @@Quickshell.Services.Notifications are backed by
  @@PowerManager, @@MediaSessions, @@NotifyIcons and @@Toasts.
- @@Quickshell.Wayland can be imported, but only `BackgroundEffect.blurRegion` does anything:
  it sets @@BlurBehind.region with @@BlurBehind.xray.

Where Windows has no equivalent of an upstream module, such as PipeWire, use the types here
from a file that is only loaded on Windows, since importing `Quickshell.Windows` fails on Linux.
@@Audio is the usual case.

## Blur

@@BlurBehind blurs what is behind part of any window, as an attached object, and the blur stays
while the window is unfocused, unlike Mica and Acrylic.

With @@BlurBehind.xray the window shows the desktop wallpaper blurred instead, as niri's xray
does. The wallpaper is blurred once per monitor with the parameters in @@WallpaperBlur, so
every xray window shows the same image and windows that meet show no seam.

Put a translucent tint over an xray blur in @@BlurBehind.tint rather than in the window's own
colour. Drawn by the window, a nearly opaque tint bands in rings.

```qml
PanelWindow {
  id: root
  color: "#80000000"

  BlurBehind.region: Region { item: root.contentItem }
  BlurBehind.xray: true
}
```

Both turn solid while Transparency effects is off or battery or energy saver is on, like
Windows' own blur.

## Other programs' windows

Windows has no compositor a shell can extend, so what niri does to other windows through window
rules is done from outside them. @@WindowRects follows where they are, and @@Hwnd.setOpacity()
fades them. Placed under them, a @@Quickshell.PanelWindow with `aboveWindows: false` sits
between the desktop and every window, which with @@BlurBehind.xray puts the blurred wallpaper
behind faded windows, as niri's xray does.

```qml
PanelWindow {
  id: root
  anchors { left: true; right: true; top: true; bottom: true }
  exclusionMode: ExclusionMode.Ignore
  aboveWindows: false
  color: "transparent"
  mask: Region {}

  WindowRects {
    id: tracked
    screen: root.screen
    windows: [someHwnd]
  }

  Variants {
    id: shapes
    model: tracked.rects
    Region {
      required property rect modelData
      x: modelData.x; y: modelData.y
      width: modelData.width; height: modelData.height
    }
  }

  BlurBehind.xray: true
  BlurBehind.region: Region { regions: shapes.instances }
}
```

## System tray

@@NotifyIcons lists the icons programs show in the notification area, while Explorer's tray
keeps working. Programs draw their own menus, so a right click calls
@@NotifyIcon.contextMenu() for the program to open its menu. Call it from a click handler, or
the menu may open behind other windows.

```qml
MouseArea {
  acceptedButtons: Qt.LeftButton | Qt.RightButton
  onClicked: mouse => {
    if (mouse.button === Qt.RightButton) {
      const pos = mapToGlobal(mouse.x, mouse.y);
      modelData.contextMenu(pos.x, pos.y);
    } else {
      modelData.click();
    }
  }
}
```

With @@Quickshell.Services.SystemTray, `hasMenu` is false, and a right click calls
`display()` instead, which opens the program's menu the same way.

## Notifications

@@Toasts lists the notifications in the Windows notification center. Windows still shows its
own banners, so turn off "Show notification banners" for each app in Settings, System,
Notifications to only see a config's popups. Reading them needs "Let desktop apps access your
notifications" in Settings, Privacy & security, Notifications.

```qml
Repeater {
  model: Toasts.toasts

  MouseArea {
    required property Toast modelData
    acceptedButtons: Qt.LeftButton | Qt.RightButton
    onClicked: mouse => {
      if (mouse.button === Qt.RightButton) modelData.remove();
      else modelData.activate();
    }
  }
}
```

Call @@Toast.activate() and @@ToastAction.invoke() from a click handler, so the app can take
the foreground.

With @@Quickshell.Services.Notifications, the `default` action does what @@Toast.activate()
does, and `dismiss()` removes the toast from the notification center.

## Window managers

Tiling window managers such as komorebi report windows by handle (HWND). @@Hwnd takes those
handles as numbers to activate or close a window, or find its process. They name displays by
device name (`\\.\DISPLAY1`), which @@Monitor.deviceName() gives for a screen.

Windows only lets a process bring a window to the foreground if it received the last input
event, so @@Hwnd.activate() and @@MediaSession.activate() work from a click handler and may
return false otherwise.
