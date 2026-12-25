# GodotNotifications addon

Copy this folder to `res://addons/notifications/`.

This is a shared C++ GDExtension for Android and iOS.

- Android binaries are in `bin/android/<abi>/` and the Android companion AAR is in `bin/android_plugin/`.
- iOS binaries are packaged as device/simulator XCFrameworks in `bin/ios/`, together with the matching `godot-cpp` XCFramework dependency.

After copying the addon, enable **GodotNotifications Export Support** in Project Settings → Plugins. The export plugin adds the Android companion AAR during Gradle exports and links Apple's `UserNotifications` framework during iOS exports. Both backends support custom notification action buttons; the iOS backend passes up to ten actions to the system, which controls how many are visible in each notification presentation.

Build artifacts are produced by the repository's GitHub Actions workflows. The iOS build must run on macOS with Xcode; it cannot be compiled on a Linux or Android-only environment.

See the repository README for the shared GDScript API and the current platform differences.
