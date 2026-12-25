extends Control

var notifications: Notifications

@onready var one_shot_button: Button = %OneShotButton
@onready var reboot_button: Button = %RebootButton
@onready var daily_button: Button = %DailyButton
@onready var weekly_button: Button = %WeeklyButton
@onready var pending_button: Button = %PendingButton
@onready var exact_button: Button = %ExactButton
@onready var check_exact_button: Button = %CheckExactButton
@onready var cancel_button: Button = %CancelButton
@onready var debug_label: Label = %DebugLabel


func _ready() -> void:
    notifications = Notifications.new()

    one_shot_button.pressed.connect(_schedule_one_shot)
    reboot_button.pressed.connect(_schedule_reboot_test)
    daily_button.pressed.connect(_schedule_daily)
    weekly_button.pressed.connect(_schedule_weekly)
    pending_button.pressed.connect(_check_pending)
    exact_button.pressed.connect(_request_exact_access)
    check_exact_button.pressed.connect(_check_exact_access)
    cancel_button.pressed.connect(_cancel_all)

    notifications.permission_result.connect(_on_permission_result)

    _log("GodotNotifications scheduling test")
    _log("Available: %s" % notifications.is_available())
    _log("Platform: %s" % notifications.get_platform_name())

    if notifications.is_available():
        _check_exact_access()
        notifications.request_permission()
        _check_pending()
    else:
        _log("Run this test on an Android export with the companion AAR enabled.")


func _schedule_one_shot() -> void:
    _schedule("one_shot_test", "One-time notification", "One-time scheduled notification fired.", 60, "none")


func _schedule_reboot_test() -> void:
    _schedule("reboot_test_5m", "Reboot test", "This notification was scheduled before reboot.", 300, "none")


func _schedule_daily() -> void:
    _schedule("daily_repeat_test", "Daily reminder", "Daily recurring notification fired.", 60, "daily")


func _schedule_weekly() -> void:
    _schedule("weekly_repeat_test", "Weekly reminder", "Weekly recurring notification fired.", 60, "weekly")


func _schedule(id: String, title: String, body: String, delay_seconds: int, repeat: String) -> void:
    if not notifications.is_available():
        _log("Cannot schedule: native notification backend is unavailable.")
        return

    var timestamp := int(Time.get_unix_time_from_system()) + delay_seconds
    var result := notifications.schedule({
        "id": id,
        "title": title,
        "body": body,
        "timestamp": timestamp,
        "exact": false,
        "repeat": repeat
    })

    _log("Schedule %s (%s): %s" % [id, repeat, result])
    _log("First delivery: %s" % Time.get_datetime_string_from_unix_time(timestamp, true))
    _check_pending()


func _check_pending() -> void:
    if notifications == null or not notifications.is_available():
        return

    var pending := notifications.get_pending()
    _log("--- Pending schedules (%d) ---" % pending.size())
    for item in pending:
        var timestamp := int(item.get("timestamp", 0))
        var when_text := Time.get_datetime_string_from_unix_time(timestamp, true) if timestamp > 0 else "unknown"
        _log("%s | repeat=%s | next=%s" % [
            item.get("id", "?"),
            item.get("repeat", "none"),
            when_text
        ])


func _request_exact_access() -> void:
    var opened := notifications.request_exact_alarm_permission()
    _log("Exact-alarm settings opened: %s" % opened)
    _log("Grant access in Android settings, return, then tap Check exact access.")


func _check_exact_access() -> void:
    _log("Exact alarm permission: %s" % notifications.can_schedule_exact())


func _cancel_all() -> void:
    notifications.cancel_all()
    _log("Cancelled all scheduled notifications and cleared visible notifications.")
    _check_pending()


func _on_permission_result(granted: bool) -> void:
    _log("Notification permission granted: %s" % granted)


func _log(message: String) -> void:
    print(message)
    if debug_label:
        debug_label.text += message + "\n"
