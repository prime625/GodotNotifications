#include "notifications.h"
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/main_loop.hpp>
#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/classes/os.hpp>
#if defined(ANDROID_ENABLED)
#include "../platforms/android/notifications_android.h"
#elif defined(IOS_ENABLED)
#include "../platforms/ios/notifications_ios.h"
#endif
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

void Notifications::_bind_methods() {
    ClassDB::bind_method(D_METHOD("is_available"), &Notifications::is_available);
    ClassDB::bind_method(D_METHOD("get_platform_name"), &Notifications::get_platform_name);
    ClassDB::bind_method(D_METHOD("request_permission"), &Notifications::request_permission);
    ClassDB::bind_method(D_METHOD("send", "notification"), &Notifications::send);
    ClassDB::bind_method(D_METHOD("consume_action"), &Notifications::consume_action);
    ClassDB::bind_method(D_METHOD("schedule", "notification"), &Notifications::schedule);
    ClassDB::bind_method(D_METHOD("can_schedule_exact"), &Notifications::can_schedule_exact);
    ClassDB::bind_method(D_METHOD("request_exact_alarm_permission"), &Notifications::request_exact_alarm_permission);
    ClassDB::bind_method(D_METHOD("cancel", "id"), &Notifications::cancel);
    ClassDB::bind_method(D_METHOD("cancel_all"), &Notifications::cancel_all);
    ClassDB::bind_method(D_METHOD("get_pending"), &Notifications::get_pending);

    ClassDB::bind_method(D_METHOD("_on_permission_request_result", "permission", "granted"), &Notifications::_on_permission_request_result);
    ClassDB::bind_method(D_METHOD("_emit_permission_result", "granted"), &Notifications::_emit_permission_result);

    ADD_SIGNAL(MethodInfo("permission_result", PropertyInfo(Variant::BOOL, "granted")));
    ADD_SIGNAL(MethodInfo("notification_received", PropertyInfo(Variant::DICTIONARY, "data")));
    ADD_SIGNAL(MethodInfo("notification_opened", PropertyInfo(Variant::DICTIONARY, "data")));
    ADD_SIGNAL(MethodInfo("notification_action", PropertyInfo(Variant::STRING, "id"),
        PropertyInfo(Variant::STRING, "action"), PropertyInfo(Variant::STRING, "text")));
}

bool Notifications::is_available() const {
#ifdef ANDROID_ENABLED
    return android_notifications_is_available();
#elif defined(IOS_ENABLED)
    return ios_notifications_is_available();
#else
    return false;
#endif
}

String Notifications::get_platform_name() const {
#ifdef ANDROID_ENABLED
    return "Android";
#elif defined(IOS_ENABLED)
    return "iOS";
#else
    return "Unsupported";
#endif
}

void Notifications::request_permission() {
#ifdef ANDROID_ENABLED
    const String permission = "android.permission.POST_NOTIFICATIONS";
    Object *main_loop = Engine::get_singleton()->get_main_loop();
    const Callable callback = Callable(this, "_on_permission_request_result");

    if (main_loop != nullptr && !main_loop->is_connected("on_request_permissions_result", callback)) {
        main_loop->connect("on_request_permissions_result", callback);
    }

    // Godot returns true immediately when the permission is already granted.
    // Otherwise, the result arrives asynchronously through MainLoop's signal.
    const bool already_granted = OS::get_singleton()->request_permission(permission);
    if (already_granted) {
        _emit_permission_result(true);
    }
#elif defined(IOS_ENABLED)
    ios_notifications_request_permission(Callable(this, "_emit_permission_result"));
#else
    _emit_permission_result(false);
#endif
}

void Notifications::_on_permission_request_result(const String &p_permission, bool p_granted) {
    if (p_permission == "android.permission.POST_NOTIFICATIONS") {
        _emit_permission_result(p_granted);
    }
}

bool Notifications::send(const Dictionary &p_notification) {
#ifdef ANDROID_ENABLED
    return android_notifications_send(p_notification);
#elif defined(IOS_ENABLED)
    return ios_notifications_send(p_notification);
#else
    (void)p_notification;
    UtilityFunctions::push_warning("GodotNotifications: native notifications are available on Android and iOS only.");
    return false;
#endif
}

Dictionary Notifications::consume_action() {
#ifdef ANDROID_ENABLED
    Dictionary data = android_notifications_consume_action();
    if (!data.is_empty()) {
        String action = String(data.get("action", ""));
        String id = String(data.get("id", ""));
        if (action == "open") {
            _emit_notification_opened(data);
        } else {
            _emit_notification_action(id, action, String(data.get("text", "")));
        }
    }
    return data;
#elif defined(IOS_ENABLED)
    Dictionary data = ios_notifications_consume_action();
    if (!data.is_empty()) {
        String action = String(data.get("action", "open"));
        String id = String(data.get("id", ""));
        if (action == "open") {
            _emit_notification_opened(data);
        } else {
            _emit_notification_action(id, action, String(data.get("text", "")));
        }
    }
    return data;
#else
    return Dictionary();
#endif
}

bool Notifications::schedule(const Dictionary &p_notification) {
#ifdef ANDROID_ENABLED
    return android_notifications_schedule(p_notification);
#elif defined(IOS_ENABLED)
    return ios_notifications_schedule(p_notification);
#else
    (void)p_notification;
    return false;
#endif
}

bool Notifications::can_schedule_exact() const {
#ifdef ANDROID_ENABLED
    return android_notifications_can_schedule_exact();
#elif defined(IOS_ENABLED)
    // iOS has no separate exact-alarm permission. Delivery timing remains system-managed.
    return true;
#else
    return false;
#endif
}

bool Notifications::request_exact_alarm_permission() {
#ifdef ANDROID_ENABLED
    return android_notifications_request_exact_permission();
#elif defined(IOS_ENABLED)
    // There is no iOS equivalent to Android's exact-alarm settings permission.
    return true;
#else
    return false;
#endif
}

bool Notifications::cancel(const String &p_id) {
#ifdef ANDROID_ENABLED
    return android_notifications_cancel(p_id);
#elif defined(IOS_ENABLED)
    return ios_notifications_cancel(p_id);
#else
    (void)p_id;
    return false;
#endif
}

void Notifications::cancel_all() {
#ifdef ANDROID_ENABLED
    android_notifications_cancel_all();
#elif defined(IOS_ENABLED)
    ios_notifications_cancel_all();
#endif
}

Array Notifications::get_pending() const {
#ifdef ANDROID_ENABLED
    return android_notifications_get_pending();
#elif defined(IOS_ENABLED)
    return ios_notifications_get_pending();
#else
    return Array();
#endif
}

void Notifications::_emit_permission_result(bool p_granted) {
    emit_signal("permission_result", p_granted);
}
void Notifications::_emit_notification_opened(const Dictionary &p_data) {
    emit_signal("notification_opened", p_data);
}
void Notifications::_emit_notification_action(const String &p_id, const String &p_action, const String &p_text) {
    emit_signal("notification_action", p_id, p_action, p_text);
}
