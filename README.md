# GodotNotifications

A native Android notification GDExtension for Godot 4.7.x.

## Architecture

- C++ GDExtension (`.so`) with no Android v2 plugin.
- No AAR, Java plugin module, custom Gradle plugin, or custom Android build template.
- Android framework calls are made through Godot's built-in `JavaClassWrapper` and `AndroidRuntime` singletons, following the approach used by GodotGalleryBridge.
- Android native libraries are built in GitHub Actions for ARM64, ARM32, x86_64, and x86.

## Current implementation

Implemented in this version:
- Check whether the Android Java bridge is available.
- Request `POST_NOTIFICATIONS` permission using Godot's `OS.request_permission`.
- Create notification channels.
- Post an immediate local notification.
- Cancel a notification by its string ID.
- Cancel all notifications.

Not implemented yet:
- Durable scheduled notifications (including delivery after the app process is killed).
- Notification tap/open callbacks and action buttons.
- iOS backend.

The `schedule()` method currently returns `false` and warns that scheduling is not implemented. It does not pretend to schedule a notification.

## GDScript example

```gdscript
extends Node

var notifications: Notifications

func _ready() -> void:
    notifications = Notifications.new()
    notifications.permission_result.connect(_on_permission_result)

    print("Available: ", notifications.is_available())
    print("Platform: ", notifications.get_platform_name())

    notifications.request_permission()

func _on_permission_result(granted: bool) -> void:
    print("Notification permission: ", granted)

    if not granted:
        return

    var sent := notifications.send({
        "id": "daily_devotion",
        "title": "Time with God",
        "body": "Your daily devotion is waiting.",
        "channel": "devotions",
        "channel_name": "Devotions",
        "sound": true
    })

    print("Notification sent: ", sent)
```

## Android permission

Android 13 (API 33) and newer require the `POST_NOTIFICATIONS` runtime permission. The exported app manifest must declare `android.permission.POST_NOTIFICATIONS` as well.

Add that permission to the Android export preset / manifest if your Godot template does not already include it. The extension itself does not modify the Android manifest because it is a standalone `.so` addon.

Android notification channels are created automatically on the first send. Android 8.0 (API 26) or newer is required by this initial backend.

## Build

Open GitHub Actions and run **Build Android GDExtension (All ABIs)**.

Download the `GodotNotifications-Android-Addon` artifact, extract it, and copy `addons/notifications` into your project.

The `.gdextension` file maps debug and release Android exports to the same ABI-specific prebuilt `.so`, as in GodotGalleryBridge.

## Compatibility

Targets Godot 4.7.x and `godot-cpp` 10.0.0-stable / API 4.7. Keep those versions aligned.
