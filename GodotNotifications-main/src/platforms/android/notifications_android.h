#pragma once

#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/array.hpp>

namespace godot {
bool android_notifications_is_available();
bool android_notifications_send(const Dictionary &p_notification);
Dictionary android_notifications_consume_action();
bool android_notifications_schedule(const Dictionary &p_notification);
bool android_notifications_can_schedule_exact();
bool android_notifications_request_exact_permission();
bool android_notifications_cancel(const String &p_id);
void android_notifications_cancel_all_scheduled();
Array android_notifications_get_pending();
void android_notifications_cancel_all();
}