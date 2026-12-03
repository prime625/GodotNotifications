#include "notifications.h"
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/main_loop.hpp>
#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

void Notifications::_bind_methods() {
    ClassDB::bind_method(D_METHOD("is_available"), &Notifications::is_available);
    ClassDB::bind_method(D_METHOD("get_platform_name"), &Notifications::get_platform_name);
    ClassDB::bind_method(D_METHOD("request_permission"), &Notifications::request_permission);
    ClassDB::bind_method(D_METHOD("send", "notification"), &Notifications::send);
    ClassDB::bind_method(D_METHOD("schedule", "notification"), &Notifications::schedule);
    ClassDB::bind_method(D_METHOD("cancel", "id"), &Notifications::cancel);
    ClassDB::bind_method(D_METHOD("cancel_all"), &Notifications::cancel_all);
    ClassDB::bind_method(D_METHOD("get_pending"), &Notifications::get_pending);

    ClassDB::bind_method(D_METHOD("_on_permission_request_result", "permission", "granted"), &Notifications::_on_permission_request_result);

    ADD_SIGNAL(MethodInfo("permission_result", PropertyInfo(Variant::BOOL, "granted")));
    ADD_SIGNAL(MethodInfo("notification_received", PropertyInfo(Variant::DICTIONARY, "data")));
    ADD_SIGNAL(MethodInfo("notification_opened", PropertyInfo(Variant::DICTIONARY, "data")));
    ADD_SIGNAL(MethodInfo("notification_action", PropertyInfo(Variant::STRING, "id"),
        PropertyInfo(Variant::STRING, "action"), PropertyInfo(Variant::STRING, "text")));
}

bool Notifications::is_available() const {
#ifdef ANDROID_ENABLED
    return true;
#elif defined(IOS_ENABLED)
    return true;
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
    Engine *engine = Engine::get_singleton();
    if (engine == nullptr || !engine->has_singleton("GodotNotifications")) {
        UtilityFunctions::push_warning(
            "GodotNotifications: Android Java plugin singleton was not registered. "
            "Check that the GodotNotifications editor plugin is enabled, the AAR is included "
            "in the Gradle export, and the exported APK was rebuilt and reinstalled."
        );
        return false;
    }

    Object *plugin = engine->get_singleton("GodotNotifications");
    if (plugin == nullptr) {
        UtilityFunctions::push_warning("GodotNotifications: Java plugin singleton lookup failed.");
        return false;
    }

    const String title = String(p_notification.get("title", "Notification"));
    const String body = String(p_notification.get("body", ""));
    const String channel = String(p_notification.get("channel", "general"));
    const String id = String(p_notification.get("id", "notification"));

    // Android notification IDs are integers. Hash the caller's stable string ID.
    int notification_id = static_cast<int>(id.hash() & 0x7fffffff);
    if (notification_id == 0) notification_id = 1;

    Variant result = plugin->call("showBasicNotification", title, body, notification_id, channel);
    return result.get_type() == Variant::BOOL && static_cast<bool>(result);
#else
    (void)p_notification;
    UtilityFunctions::push_warning("GodotNotifications: send() is currently implemented for Android only.");
    return false;
#endif
}

bool Notifications::schedule(const Dictionary &p_notification) {
    UtilityFunctions::push_warning("GodotNotifications: schedule() backend is not wired yet.");
    return false;
}

bool Notifications::cancel(const String &p_id) {
    (void)p_id;
    return false;
}

void Notifications::cancel_all() {}

Array Notifications::get_pending() const {
    return Array();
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
