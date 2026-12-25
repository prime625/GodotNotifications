# Android companion (Plugin v2)

This Android library provides the manifest-declared alarm receiver and boot receiver required for notifications to be delivered when the Godot process is not running.

Build from this directory with:

```bash
gradle :plugin:assembleRelease
```

The release AAR is copied by CI to `addons/notifications/bin/android_plugin/notifications-release.aar`.

This is an initial implementation scaffold. Exact alarm access, date/time recurrence semantics, Android 13+ runtime permission, notification tap/action routing, and integration with the C++ `Notifications.schedule()` API still require device validation and follow-up work. Daily/weekly currently repeat by fixed elapsed intervals; they are not yet wall-clock/calendar recurrence.