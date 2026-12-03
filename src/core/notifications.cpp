#include "notifications.h"
#include <godot_cpp/core/class_db.hpp>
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
    // Implemented by the platform bridge in the next stage.
    _emit_permission_result(false);
}

bool Notifications::send(const Dictionary &p_notification) {
    UtilityFunctions::push_warning("GodotNotifications: send() backend is not wired yet.");
    return false;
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