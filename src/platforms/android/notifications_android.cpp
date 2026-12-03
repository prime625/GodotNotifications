#include "notifications_android.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

namespace {

// JavaObject and JavaClass instances are RefCounted. Do not keep only a raw
// Object* obtained from a temporary Variant: when that Variant is destroyed,
// the Java wrapper can be released and the raw pointer becomes invalid.
Ref<RefCounted> as_ref_counted(const Variant &p_value) {
    if (p_value.get_type() != Variant::OBJECT) {
        return Ref<RefCounted>();
    }

    Object *object = p_value;
    if (object == nullptr) {
        return Ref<RefCounted>();
    }

    RefCounted *ref_counted = Object::cast_to<RefCounted>(object);
    if (ref_counted == nullptr) {
        return Ref<RefCounted>();
    }

    return Ref<RefCounted>(ref_counted);
}

String java_exception(Object *p_wrapper) {
    if (p_wrapper == nullptr) {
        return "JavaClassWrapper is unavailable.";
    }

    Variant exception_value = p_wrapper->call("get_exception");
    Ref<RefCounted> exception_object = as_ref_counted(exception_value);
    if (exception_object.is_null()) {
        return "";
    }

    Variant message = exception_object->call("toString");
    return message.get_type() == Variant::NIL ? exception_value.stringify() : message.stringify();
}

Ref<RefCounted> get_android_context(Object **r_wrapper, String *r_error) {
    Engine *engine = Engine::get_singleton();
    if (engine == nullptr || !engine->has_singleton("JavaClassWrapper") ||
            !engine->has_singleton("AndroidRuntime")) {
        *r_error = "Godot Android JavaClassWrapper or AndroidRuntime singleton is unavailable.";
        return Ref<RefCounted>();
    }

    Object *wrapper = engine->get_singleton("JavaClassWrapper");
    Object *runtime = engine->get_singleton("AndroidRuntime");

    Variant context_value = runtime->call("getApplicationContext");
    *r_error = java_exception(wrapper);
    if (!r_error->is_empty()) {
        *r_error = String("Could not obtain Android ApplicationContext: ") + *r_error;
        return Ref<RefCounted>();
    }

    Ref<RefCounted> context = as_ref_counted(context_value);
    if (context.is_null()) {
        *r_error = String("AndroidRuntime.getApplicationContext() did not return a RefCounted Java object (Variant type: ") +
                itos(context_value.get_type()) + ").";
        return Ref<RefCounted>();
    }

    *r_wrapper = wrapper;
    return context;
}

bool create_channel(Object *p_wrapper, const Ref<RefCounted> &p_context,
        const String &p_channel_id, const String &p_channel_name, String *r_error) {
    Variant manager_value = p_context->call("getSystemService", String("notification"));
    *r_error = java_exception(p_wrapper);
    Ref<RefCounted> manager = as_ref_counted(manager_value);
    if (!r_error->is_empty() || manager.is_null()) {
        if (r_error->is_empty()) {
            *r_error = String("Android NotificationManager is unavailable (returned Variant type: ") +
                    itos(manager_value.get_type()) + ").";
        }
        return false;
    }

    Variant channel_class_value = p_wrapper->call("wrap", String("android.app.NotificationChannel"));
    *r_error = java_exception(p_wrapper);
    Ref<RefCounted> channel_class = as_ref_counted(channel_class_value);
    if (!r_error->is_empty() || channel_class.is_null()) {
        if (r_error->is_empty()) {
            *r_error = "Could not access android.app.NotificationChannel.";
        }
        return false;
    }

    // NotificationManager.IMPORTANCE_DEFAULT = 3.
    Variant channel_value = channel_class->call("NotificationChannel", p_channel_id, p_channel_name, 3);
    *r_error = java_exception(p_wrapper);
    Ref<RefCounted> channel = as_ref_counted(channel_value);
    if (!r_error->is_empty() || channel.is_null()) {
        if (r_error->is_empty()) {
            *r_error = "Could not create the Android notification channel.";
        }
        return false;
    }

    channel->call("setDescription", String("Notifications from Godot."));
    *r_error = java_exception(p_wrapper);
    if (!r_error->is_empty()) {
        *r_error = String("Could not set channel description: ") + *r_error;
        return false;
    }

    manager->call("createNotificationChannel", channel_value);
    *r_error = java_exception(p_wrapper);
    if (!r_error->is_empty()) {
        *r_error = String("Could not create notification channel: ") + *r_error;
        return false;
    }

    return true;
}

int notification_id_from_string(const String &p_id) {
    int id = static_cast<int>(p_id.hash() & 0x7fffffff);
    return id == 0 ? 1 : id;
}

} // namespace

namespace godot {

bool android_notifications_is_available() {
#ifdef ANDROID_ENABLED
    Engine *engine = Engine::get_singleton();
    return engine != nullptr && engine->has_singleton("JavaClassWrapper") &&
            engine->has_singleton("AndroidRuntime");
#else
    return false;
#endif
}

bool android_notifications_send(const Dictionary &p_notification) {
#ifndef ANDROID_ENABLED
    (void)p_notification;
    return false;
#else
    String error;
    Object *wrapper = nullptr;
    Ref<RefCounted> context = get_android_context(&wrapper, &error);
    if (context.is_null()) {
        UtilityFunctions::push_error(String("GodotNotifications: ") + error);
        return false;
    }

    String title = String(p_notification.get("title", "Notification"));
    String body = String(p_notification.get("body", ""));
    String channel_id = String(p_notification.get("channel", "general"));
    String channel_name = String(p_notification.get("channel_name", channel_id));
    String id_string = String(p_notification.get("id", "notification"));
    bool sound = bool(p_notification.get("sound", true));

    if (channel_id.is_empty()) {
        channel_id = "general";
    }
    if (channel_name.is_empty()) {
        channel_name = channel_id;
    }

    if (!create_channel(wrapper, context, channel_id, channel_name, &error)) {
        UtilityFunctions::push_error(String("GodotNotifications: ") + error);
        return false;
    }

    Variant manager_value = context->call("getSystemService", String("notification"));
    error = java_exception(wrapper);
    Ref<RefCounted> manager = as_ref_counted(manager_value);
    if (!error.is_empty() || manager.is_null()) {
        UtilityFunctions::push_error(error.is_empty()
                ? String("GodotNotifications: NotificationManager is unavailable (returned Variant type: ") +
                        itos(manager_value.get_type()) + ")."
                : String("GodotNotifications: ") + error);
        return false;
    }

    Variant builder_class_value = wrapper->call("wrap", String("android.app.Notification$Builder"));
    error = java_exception(wrapper);
    Ref<RefCounted> builder_class = as_ref_counted(builder_class_value);
    if (!error.is_empty() || builder_class.is_null()) {
        UtilityFunctions::push_error(error.is_empty()
                ? "GodotNotifications: Notification.Builder is unavailable."
                : String("GodotNotifications: ") + error);
        return false;
    }

    // The channel-aware constructor requires Android 8.0 (API 26+) or newer.
    Variant builder_value = builder_class->call("Notification$Builder", context, channel_id);
    error = java_exception(wrapper);
    Ref<RefCounted> builder = as_ref_counted(builder_value);
    if (!error.is_empty() || builder.is_null()) {
        UtilityFunctions::push_error(error.is_empty()
                ? "GodotNotifications: Could not create Notification.Builder (Android 8.0+ required)."
                : String("GodotNotifications: Could not create Notification.Builder: ") + error);
        return false;
    }

    // Android's built-in status notification icon.
    builder->call("setSmallIcon", 17301651);
    error = java_exception(wrapper);
    if (!error.is_empty()) {
        UtilityFunctions::push_error(String("GodotNotifications: setSmallIcon failed: ") + error);
        return false;
    }

    builder->call("setContentTitle", title);
    error = java_exception(wrapper);
    if (!error.is_empty()) {
        UtilityFunctions::push_error(String("GodotNotifications: setContentTitle failed: ") + error);
        return false;
    }

    builder->call("setContentText", body);
    error = java_exception(wrapper);
    if (!error.is_empty()) {
        UtilityFunctions::push_error(String("GodotNotifications: setContentText failed: ") + error);
        return false;
    }

    builder->call("setAutoCancel", true);
    error = java_exception(wrapper);
    if (!error.is_empty()) {
        UtilityFunctions::push_error(String("GodotNotifications: setAutoCancel failed: ") + error);
        return false;
    }

    if (sound) {
        // Notification.DEFAULT_SOUND = 1.
        builder->call("setDefaults", 1);
        error = java_exception(wrapper);
        if (!error.is_empty()) {
            UtilityFunctions::push_error(String("GodotNotifications: setDefaults failed: ") + error);
            return false;
        }
    }

    Variant notification_value = builder->call("build");
    error = java_exception(wrapper);
    Ref<RefCounted> notification_object = as_ref_counted(notification_value);
    if (!error.is_empty() || notification_object.is_null()) {
        UtilityFunctions::push_error(error.is_empty()
                ? "GodotNotifications: Notification.Builder.build() returned null."
                : String("GodotNotifications: Could not build notification: ") + error);
        return false;
    }

    manager->call("notify", notification_id_from_string(id_string), notification_value);
    error = java_exception(wrapper);
    if (!error.is_empty()) {
        UtilityFunctions::push_error(String("GodotNotifications: notify() failed: ") + error);
        return false;
    }

    return true;
#endif
}

bool android_notifications_cancel(const String &p_id) {
#ifndef ANDROID_ENABLED
    (void)p_id;
    return false;
#else
    String error;
    Object *wrapper = nullptr;
    Ref<RefCounted> context = get_android_context(&wrapper, &error);
    if (context.is_null()) {
        UtilityFunctions::push_error(String("GodotNotifications: ") + error);
        return false;
    }

    Variant manager_value = context->call("getSystemService", String("notification"));
    error = java_exception(wrapper);
    Ref<RefCounted> manager = as_ref_counted(manager_value);
    if (!error.is_empty() || manager.is_null()) {
        UtilityFunctions::push_error(error.is_empty()
                ? String("GodotNotifications: NotificationManager is unavailable (returned Variant type: ") +
                        itos(manager_value.get_type()) + ")."
                : String("GodotNotifications: ") + error);
        return false;
    }

    manager->call("cancel", notification_id_from_string(p_id));
    error = java_exception(wrapper);
    if (!error.is_empty()) {
        UtilityFunctions::push_error(String("GodotNotifications: cancel() failed: ") + error);
        return false;
    }

    return true;
#endif
}

void android_notifications_cancel_all() {
#ifdef ANDROID_ENABLED
    String error;
    Object *wrapper = nullptr;
    Ref<RefCounted> context = get_android_context(&wrapper, &error);
    if (context.is_null()) {
        UtilityFunctions::push_error(String("GodotNotifications: ") + error);
        return;
    }

    Variant manager_value = context->call("getSystemService", String("notification"));
    error = java_exception(wrapper);
    Ref<RefCounted> manager = as_ref_counted(manager_value);
    if (!error.is_empty() || manager.is_null()) {
        UtilityFunctions::push_error(error.is_empty()
                ? String("GodotNotifications: NotificationManager is unavailable (returned Variant type: ") +
                        itos(manager_value.get_type()) + ")."
                : String("GodotNotifications: ") + error);
        return;
    }

    manager->call("cancelAll");
    error = java_exception(wrapper);
    if (!error.is_empty()) {
        UtilityFunctions::push_error(String("GodotNotifications: cancelAll() failed: ") + error);
    }
#endif
}

} // namespace godot
