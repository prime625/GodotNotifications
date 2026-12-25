# GodotNotifications

A native Android and iOS notification GDExtension for Godot 4.7.x and later compatible Godot 4.x releases.

## Architecture

- The shared C++ GDExtension exposes one GDScript API on both mobile platforms.
- Android uses an ABI-specific `.so` plus the Android companion AAR for durable `AlarmManager` scheduling and reboot restoration.
- iOS uses an Objective-C++ `UserNotifications` backend packaged as an XCFramework for iOS devices and simulators.
- iOS scheduled notification records are mirrored in `UserDefaults` so `get_pending()` can return the addon's own schedule list.

## Current implementation

Android: permission requests, channels, immediate notifications, cancellation, notification actions/open intents, scheduled one-time notifications, daily/weekly recurrence, pending schedule listing, and reboot/package-replacement restoration.

iOS: notification permission requests, immediate local notifications, one-time scheduled notifications, daily/weekly calendar repeats, cancellation, pending schedule listing, custom notification action buttons, and notification tap/action payload consumption.

The platform APIs are not identical. Android-only exact-alarm settings, rich styles, and channel controls are not fully reproduced on iOS. iOS delivery is controlled by the operating system and may be delayed by system policy. Both backends still require real-device testing.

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
        "sound": true,
        "big_text": "Your full message appears when the notification is expanded.",
        "subtext": "Daily reminder",
        "summary_text": "Open the app to continue",
        "color": 0x4A90E2,
        "priority": 1,
        "category": "reminder",
        "auto_cancel": true,
        "show_when": true
    })

    print("Notification sent: ", sent)
```

## iOS support

The iOS backend uses Apple's `UNUserNotificationCenter`. Build it on macOS with Xcode; the GitHub Actions workflow **Build iOS GDExtension** creates device/simulator XCFrameworks for debug and release. Download the `GodotNotifications-iOS-Addon` artifact and copy `addons/notifications` into your project, replacing the existing addon folder so the `.gdextension` file and both XCFramework dependencies are included.

In the Godot editor, enable **GodotNotifications Export Support** under Project Settings → Plugins. This export plugin links the iOS `UserNotifications` system framework into the exported Xcode project and continues to add the Android companion AAR for Android Gradle exports. Then export through Godot's iOS export preset using the iOS export template that exactly matches your installed Godot editor version (4.8 in your current project).

Call `request_permission()` and listen for `permission_result` just as on Android. iOS does not have Android's exact-alarm permission screen; `can_schedule_exact()` returns `true` for API compatibility, but that does not guarantee exact delivery. `schedule()` uses local calendar triggers for `none`, `daily`, and `weekly` repeats. For repeating iOS reminders, the calendar trigger starts at the next matching local time/weekday; unlike Android's alarm backend, it does not preserve a distant first-occurrence anchor when the supplied timestamp is several days ahead.

The iOS backend installs a notification-center delegate only when another delegate has not already been assigned. If another iOS plugin or native app integration already owns that delegate, this addon leaves it untouched; that integration must handle foreground presentation and notification-tap/action callbacks itself. iOS action categories are registered before the notification request is submitted, and existing categories from the host app or other plugins are preserved.

## Android permission

Android 13 (API 33) and newer require the `POST_NOTIFICATIONS` runtime permission. The exported app manifest must declare `android.permission.POST_NOTIFICATIONS` as well.

Add that permission to the Android export preset / manifest if your Godot template does not already include it. The extension itself does not modify the Android manifest because it is a standalone `.so` addon.

Android notification channels are created automatically on the first send. Android 8.0 (API 26) or newer is required by this initial backend.

## Scheduled notifications (Android)

`schedule()` accepts a Unix timestamp in **seconds**:

```gdscript
var when := int(Time.get_unix_time_from_system()) + 60
var scheduled := notifications.schedule({
    "id": "reminder_1",
    "title": "Reminder",
    "body": "This should appear in about one minute.",
    "timestamp": when,
    "exact": false, # Inexact alarms are more battery-friendly.
    "repeat": "none" # "daily" or "weekly" are also supported.
})
print("Scheduled: ", scheduled)
print("Pending: ", notifications.get_pending())
```

For exact timing on Android 12+, check and request the special access before scheduling:

```gdscript
if not notifications.can_schedule_exact():
    notifications.request_exact_alarm_permission()
    # The user must approve the Android settings screen. Check again
    # after returning to the app.

notifications.schedule({
    "id": "exact_reminder",
    "title": "Exact reminder",
    "body": "Reminder",
    "timestamp": int(Time.get_unix_time_from_system()) + 120,
    "exact": true
})
```

`can_schedule_exact()` reports current special access. `request_exact_alarm_permission()` opens Android's system settings screen; it does not grant access automatically. If exact access is unavailable, the current backend falls back to an inexact alarm.

### Important Android lifecycle behaviour

- Swiping the app away from Recents normally does not cancel an `AlarmManager` alarm. The receiver can post the notification without starting Godot.
- Reboot clears scheduled alarms; `BootReceiver` recreates them from persisted app data after Android sends `BOOT_COMPLETED`.
- Android force-stop is different: alarms and receivers for the package are suppressed until the user manually launches the app again. This is enforced by Android and cannot be bypassed by the addon.
- OEM battery management may delay background work. Test on the target device.
- Exact alarms are subject to Android special access and platform policy. Inexact alarms may be delayed.

## Build

Open GitHub Actions and run **Build Android GDExtension (All ABIs)** for Android or **Build iOS GDExtension** for iOS. The iOS workflow runs on macOS because Apple SDKs and Xcode are required.

For Android, download the `GodotNotifications-Android-Addon` artifact. For iOS, download the `GodotNotifications-iOS-Addon` artifact. Extract the relevant archive and copy `addons/notifications` into your project.

The `.gdextension` file maps Android exports to ABI-specific `.so` files and iOS exports to debug/release XCFrameworks, with the matching `godot-cpp` XCFramework listed as an iOS dependency.

## Compatibility

Targets Godot 4.7.x and `godot-cpp` 10.0.0-stable / API 4.7. The extension descriptor declares compatibility minimum 4.7; use matching Godot export templates and test the final iOS archive on a physical device.


## Rich notification options (Android)

`send()` accepts these optional keys in addition to `id`, `title`, `body`, `channel`, `channel_name`, and `sound`:

- `big_text`: expanded content rendered with Android `Notification.BigTextStyle`. When omitted or empty, the regular compact notification is used.
- `summary_text`: optional summary shown by `BigTextStyle`.
- `subtext`: optional secondary line.
- `color`: optional notification accent color. Accepts RGB (`0xRRGGBB`) or ARGB (`0xAARRGGBB`) integer values.
- `priority`: Android priority from `-2` (minimum) through `2` (maximum); defaults to `0` (default). Android 8.0+ channel importance and user settings take precedence over legacy priority.
- `category`: optional Android category string, such as `"reminder"`, `"message"`, or `"event"`.
- `auto_cancel`: whether tapping the notification dismisses it; defaults to `true`.
- `show_when`: whether to display the notification timestamp; defaults to `true`.

Android controls the final notification layout and may alter colors or presentation based on device theme, API level, and user settings. Notification channel settings are user-controlled after channel creation.


## Notification actions (Android)

`send()` accepts an optional `actions` Array. Each item is a Dictionary with:

- `id`: unique action identifier (required).
- `title`: button label (required).
- `icon`: optional Android drawable resource ID; defaults to `0` (no custom icon).

Example:

```gdscript
notifications.notification_opened.connect(func(data):
    print("Notification opened: ", data)
)
notifications.notification_action.connect(func(id, action, text):
    print("Notification action: ", id, " / ", action)
)

notifications.send({
    "id": "build_finished",
    "title": "Build finished",
    "body": "Your Android build is ready.",
    "channel": "builds",
    "channel_name": "Builds",
    "actions": [
        {"id": "open_build", "title": "Open"},
        {"id": "view_log", "title": "View log"}
    ]
})

# Call when the app starts/resumes to consume a notification launch action.
var action_data := notifications.consume_action()
if not action_data.is_empty():
    print(action_data)
```

Action buttons and notification taps reopen the Godot app and pass the notification
ID/action ID through the Activity launch Intent. Call `consume_action()` on startup
(or when the app resumes) to consume the payload. The method emits
`notification_opened` for the default `open` action and `notification_action` for
custom action IDs. This Java-free backend does not yet support executing an action
while the app remains fully closed without opening it; that requires a native
Android receiver/service and manifest integration. A dedicated dismiss-only button
will be added with that receiver-based milestone rather than pretending a launch
action is a background dismiss operation.



## Notification actions (iOS)

Both `send()` and `schedule()` accept the same optional `actions` Array used by Android. Each entry requires `id` and `title`. This addon passes up to ten actions to iOS; compact banners may show only the first two, depending on the notification presentation and available space.

```gdscript
notifications.notification_opened.connect(func(data):
    print("Notification opened: ", data)
)

notifications.notification_action.connect(func(id, action, text):
    print("Notification ", id, " action: ", action, " text: ", text)
)

notifications.send({
    "id": "verse_of_the_day",
    "title": "Your verse is ready",
    "body": "Take a moment to read today's verse.",
    "actions": [
        {"id": "read_verse", "title": "Read verse"},
        {"id": "remind_later", "title": "Remind me later"},
        {"id": "mark_read", "title": "Mark read"}
    ]
})
```

Supported iOS-only action options:

- `foreground`: whether tapping the action should bring the app to the foreground; defaults to `true`.
- `destructive`: marks the action as destructive in the system UI; defaults to `false`.
- `authentication_required`: asks iOS to require device authentication before performing the action; defaults to `false`.

Action identifiers are returned through `notification_action(id, action, text)` after `consume_action()` is called. For standard button actions, `text` is an empty string. iOS text-input actions are not implemented yet. When `foreground` is `false`, the action does not request foreground activation; consume its saved payload the next time the app is opened/resumed. iOS controls how many buttons are visible in each presentation; compact banners commonly show only the first two actions, while an expanded notification can expose more.

## Android background scheduling companion (initial integration)

The repository now includes an Android Plugin v2 library under `android/plugin`. It provides an AlarmManager receiver, a boot receiver, persistent schedule records, and a Godot singleton named `GodotNotifications`. The C++ `schedule()`, scheduled cancellation, and `get_pending()` methods are wired to that singleton.

For Android exports, enable the `GodotNotifications Android Export` editor plugin in Project Settings → Plugins and enable Gradle Build in the Android export preset. The companion AAR is supplied by the GitHub Actions build artifact.

**Current limitations:** the first scheduling API accepts a Unix `timestamp` in seconds. Daily and weekly repeats currently use fixed 24-hour / 7-day intervals after delivery, not local-calendar wall-clock recurrence. Exact-alarm permission UX, action/tap callbacks, and full device validation are still pending. Android force-stop prevents alarms until the user launches the app again.
