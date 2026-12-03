#include "notifications_android.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

namespace {

Object *as_object(const Variant &p_value) {
    if (p_value.get_type() != Variant::OBJECT) return nullptr;
    return p_value;
}

String java_exception(Object *p_wrapper) {
    if (p_wrapper == nullptr) return "JavaClassWrapper is unavailable.";
    Variant exception = p_wrapper->call("get_exception");
    Object *exception_object = as_object(exception);
    if (exception_object == nullptr) return "";
    Variant message = exception_object->call("toString");
    return message.get_type() == Variant::NIL ? exception.stringify() : message.stringify();
}

bool get_android_context(Object **r_wrapper, Variant *r_context_value, String *r_error) {
    Engine *engine = Engine::get_singleton();
    if (engine == nullptr || !engine->has_singleton("JavaClassWrapper") ||
            !engine->has_singleton("AndroidRuntime")) {
        *r_error = "Godot Android JavaClassWrapper or AndroidRuntime singleton is unavailable.";
        return false;
    }

    Object *wrapper = engine->get_singleton("JavaClassWrapper");
    Object *runtime = engine->get_singleton("AndroidRuntime");

    // Keep the returned JavaObject in the caller-owned Variant. Returning only
    // Object* would let the temporary Variant release the Java wrapper.
    *r_context_value = runtime->call("getApplicationContext");
    *r_error = java_exception(wrapper);
    if (!r_error->is_empty()) {
        *r_error = String("Could not obtain Android ApplicationContext: ") + *r_error;
        return false;
    }

    if (as_object(*r_context_value) == nullptr) {
        *r_error = "AndroidRuntime.getApplicationContext() returned null or a non-object.";
        return false;
    }

    *r_wrapper = wrapper;
    return true;
}

bool create_channel(Object *p_wrapper, Object *p_context, const String &p_channel_id,
        const String &p_channel_name, String *r_error) {
    Variant manager_value = p_context->call("getSystemService", String("notification"));
    *r_error = java_exception(p_wrapper);
    Object *manager = as_object(manager_value);
    if (!r_error->is_empty() || manager == nullptr) {
        if (r_error->is_empty()) *r_error = "Android NotificationManager is unavailable.";
        return false;
    }

    Variant channel_class_value = p_wrapper->call("wrap", String("android.app.NotificationChannel"));
    *r_error = java_exception(p_wrapper);
    Object *channel_class = as_object(channel_class_value);
    if (!r_error->is_empty() || channel_class == nullptr) {
        if (r_error->is_empty()) *r_error = "Could not access android.app.NotificationChannel.";
        return false;
    }

    // NotificationManager.IMPORTANCE_DEFAULT = 3.
    Variant channel_value = channel_class->call(
        "NotificationChannel", p_channel_id, p_channel_name, 3);
    *r_error = java_exception(p_wrapper);
    Object *channel = as_object(channel_value);
    if (!r_error->is_empty() || channel == nullptr) {
        if (r_error->is_empty()) *r_error = "Could not create the Android notification channel.";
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
    Variant context_value;
    if (!get_android_context(&wrapper, &context_value, &error)) {
        UtilityFunctions::push_error(String("GodotNotifications: ") + error);
        return false;
    }
    Object *context = as_object(context_value);

    String title = String(p_notification.get("title", "Notification"));
    String body = String(p_notification.get("body", ""));
    String channel_id = String(p_notification.get("channel", "general"));
    String channel_name = String(p_notification.get("channel_name", channel_id));
    String id_string = String(p_notification.get("id", "notification"));
    bool sound = bool(p_notification.get("sound", true));

    if (channel_id.is_empty()) channel_id = "general";
    if (channel_name.is_empty()) channel_name = channel_id;

    if (!create_channel(wrapper, context, channel_id, channel_name, &error)) {
        UtilityFunctions::push_error(String("GodotNotifications: ") + error);
        return false;
    }

    Variant manager_value = context->call("getSystemService", String("notification"));
    error = java_exception(wrapper);
    Object *manager = as_object(manager_value);
    if (!error.is_empty() || manager == nullptr) {
        UtilityFunctions::push_error(error.is_empty()
            ? "GodotNotifications: NotificationManager is unavailable."
            : String("GodotNotifications: ") + error);
        return false;
    }

    Variant builder_class_value = wrapper->call(
        "wrap", String("android.app.Notification$Builder"));
    error = java_exception(wrapper);
    Object *builder_class = as_object(builder_class_value);
    if (!error.is_empty() || builder_class == nullptr) {
        UtilityFunctions::push_error(error.is_empty()
            ? "GodotNotifications: Notification.Builder is unavailable."
            : String("GodotNotifications: ") + error);
        return false;
    }

    // Use the long-standing Builder(Context) constructor instead of the
    // API-26 Builder(Context, channelId) overload. Some JavaClassWrapper
    // overload-resolution paths fail to resolve the two-argument overload.
    Variant builder_value = builder_class->call("Builder", context);
    error = java_exception(wrapper);
    Object *builder = as_object(builder_value);
    if (!error.is_empty() || builder == nullptr) {
        UtilityFunctions::push_error(error.is_empty()
            ? String("GodotNotifications: Notification.Builder(Context) returned null (Variant type: ") +
                    itos(builder_value.get_type()) + ")."
            : String("GodotNotifications: Could not create Notification.Builder(Context): ") + error);
        return false;
    }

    // Notification channels are required on Android 8.0 (API 26+) and
    // channel creation above already ensures this channel exists.
    builder->call("setChannelId", channel_id);
    error = java_exception(wrapper);
    if (!error.is_empty()) {
        UtilityFunctions::push_error(String("GodotNotifications: setChannelId failed: ") + error);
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
    if (!error.is_empty() || as_object(notification_value) == nullptr) {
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
    Variant context_value;
    if (!get_android_context(&wrapper, &context_value, &error)) {
        UtilityFunctions::push_error(String("GodotNotifications: ") + error);
        return false;
    }
    Object *context = as_object(context_value);
    Variant manager_value = context->call("getSystemService", String("notification"));
    error = java_exception(wrapper);
    Object *manager = as_object(manager_value);
    if (!error.is_empty() || manager == nullptr) {
        UtilityFunctions::push_error(error.is_empty()
            ? "GodotNotifications: NotificationManager is unavailable."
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
    Variant context_value;
    if (!get_android_context(&wrapper, &context_value, &error)) {
        UtilityFunctions::push_error(String("GodotNotifications: ") + error);
        return;
    }
    Object *context = as_object(context_value);
    Variant manager_value = context->call("getSystemService", String("notification"));
    error = java_exception(wrapper);
    Object *manager = as_object(manager_value);
    if (!error.is_empty() || manager == nullptr) {
        UtilityFunctions::push_error(error.is_empty()
            ? "GodotNotifications: NotificationManager is unavailable."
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