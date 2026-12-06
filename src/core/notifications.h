#pragma once
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/array.hpp>

namespace godot {
class Notifications : public RefCounted {
    GDCLASS(Notifications, RefCounted)

protected:
    static void _bind_methods();

public:
    Notifications() = default;

    bool is_available() const;
    String get_platform_name() const;
    void request_permission();
    bool send(const Dictionary &p_notification);
    Dictionary consume_action();
    bool schedule(const Dictionary &p_notification);
    bool can_schedule_exact() const;
    bool request_exact_alarm_permission();
    bool cancel(const String &p_id);
    void cancel_all();
    Array get_pending() const;

    // Backend callbacks are surfaced as signals in the shared API.
    void _emit_permission_result(bool p_granted);
    void _on_permission_request_result(const String &p_permission, bool p_granted);
    void _emit_notification_opened(const Dictionary &p_data);
    void _emit_notification_action(const String &p_id, const String &p_action, const String &p_text);
};
}