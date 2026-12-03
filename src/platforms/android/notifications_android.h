#pragma once

#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

namespace godot {
bool android_notifications_is_available();
bool android_notifications_send(const Dictionary &p_notification);
bool android_notifications_cancel(const String &p_id);
void android_notifications_cancel_all();
}