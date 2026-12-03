# GodotNotifications addon

Copy this folder to `res://addons/notifications/`.

This addon is a standalone C++ GDExtension. It does not use an AAR, Android v2 plugin, or custom Gradle build.

After GitHub Actions builds the binaries, the `bin/android/<abi>/` folder contains the precompiled `.so` files. The `.gdextension` descriptor loads the matching ABI automatically.

See the repository README for the supported API and current limitations.
