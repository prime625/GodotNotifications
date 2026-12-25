#pragma once

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

namespace godot {

bool ios_notifications_is_available();
void ios_notifications_request_permission(const Callable &p_callback);
bool ios_notifications_send(const Dictionary &p_notification);
bool ios_notifications_schedule(const Dictionary &p_notification);
Dictionary ios_notifications_consume_action();
bool ios_notifications_cancel(const String &p_id);
void ios_notifications_cancel_all();
Array ios_notifications_get_pending();

} // namespace godot
