# GodotNotifications

Cross-platform notifications for Godot 4.7.2.

## Current stage

This is the initial project scaffold. The intended public API is a C++ GDExtension (`Notifications`) with platform backends:
- Android: native `.so` GDExtension + a small Godot Android v2 Java plugin (AAR) for Android lifecycle/notification integration.
- iOS: Objective-C++ backend packaged as a Godot iOS plugin (`.a` / `.xcframework`).

The Android AAR is deliberately isolated. Most feature/API work should happen in C++ and GDScript. The Java bridge should remain small and change infrequently.

## Important Android build reality

Godot's supported Android v2 plugin system requires Gradle and an AAR. The plugin is the bridge that lets Godot load the extension and receive Android lifecycle callbacks. It is not possible to package a robust `BroadcastReceiver`/background notification-action integration as a plain standalone `.so` alone.

To reduce rebuild friction:
1. Keep Java changes rare and backend-only.
2. Iterate on shared API and logic in C++.
3. Build Android `.so` files in GitHub Actions.
4. Build the AAR only when Java/manifest/plugin packaging changes, or when bundling a new native library set into it.
5. Later we can split the Java bridge AAR from native library artifacts if the final Godot packaging path supports it cleanly.

A Godot Android v2 plugin requires **Use Gradle Build** for Android export. This is a Godot platform requirement, not a project-specific preference.

## Repository layout

```text
GodotNotifications/
├── src/core/                 # Shared C++ GDExtension API
├── src/platforms/android/    # Android backend boundary
├── src/platforms/ios/        # iOS backend boundary
├── android/plugin/           # Minimal Android v2 plugin module
├── addons/notifications/     # Godot addon and extension descriptor
├── demo/                     # Minimal Godot test project
└── .github/workflows/        # CI builds
```

## Planned API

```gdscript
var notifications := Notifications.new()
notifications.permission_result.connect(_on_permission_result)
notifications.notification_opened.connect(_on_notification_opened)

notifications.request_permission()

notifications.send({
    "id": "sermon_001",
    "title": "New Sermon Available",
    "body": "Your Sunday sermon is ready.",
    "channel": "sermons",
    "sound": true,
    "badge": 1
})

notifications.schedule({
    "id": "daily_devotion",
    "title": "Time with God ❤️",
    "body": "Your daily devotion is waiting.",
    "hour": 6,
    "minute": 30,
    "repeat": "daily"
})
```

## Build status

The first commit is an architectural scaffold, not a release-ready notification implementation. The next stage is to wire the Android plugin callbacks and implement Android local notifications, channels, scheduling, and cancellation, then add iOS.