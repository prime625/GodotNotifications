#include "notifications_android.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <cstdint>

using namespace godot;

namespace {

// Keep every Java object returned by JavaClassWrapper/AndroidRuntime in a
// Variant for as long as it is used. A Variant owns the JavaObject reference;
// returning only a raw Object* from a temporary Variant would not be safe.
Object *variant_object(const Variant &p_value) {
    if (p_value.get_type() != Variant::OBJECT) {
        return nullptr;
    }
    Object *object = p_value;
    return object;
}

String java_exception(Object *p_wrapper) {
    if (p_wrapper == nullptr) {
        return "JavaClassWrapper is unavailable.";
    }

    Variant exception_value = p_wrapper->call("get_exception");
    Object *exception_object = variant_object(exception_value);
    if (exception_object == nullptr) {
        return "";
    }

    Variant message = exception_object->call("toString");
    return message.get_type() == Variant::NIL ? exception_value.stringify() : message.stringify();
}

bool get_android_context(Object **r_wrapper, Variant *r_context, String *r_error) {
    Engine *engine = Engine::get_singleton();
    if (engine == nullptr || !engine->has_singleton("JavaClassWrapper") ||
            !engine->has_singleton("AndroidRuntime")) {
        *r_error = "Godot Android JavaClassWrapper or AndroidRuntime singleton is unavailable.";
        return false;
    }

    Object *wrapper = engine->get_singleton("JavaClassWrapper");
    Object *runtime = engine->get_singleton("AndroidRuntime");

    Variant context_value = runtime->call("getApplicationContext");
    *r_error = java_exception(wrapper);
    if (!r_error->is_empty()) {
        *r_error = String("Could not obtain Android ApplicationContext: ") + *r_error;
        return false;
    }

    if (variant_object(context_value) == nullptr) {
        *r_error = String("AndroidRuntime.getApplicationContext() returned no Java object (Variant type: ") +
                itos(context_value.get_type()) + ").";
        return false;
    }

    // Copy the owning Variant to the caller so the JavaObject remains alive.
    *r_context = context_value;
    *r_wrapper = wrapper;
    return true;
}

bool create_channel(Object *p_wrapper, const Variant &p_context,
        const String &p_channel_id, const String &p_channel_name, String *r_error) {
    Object *context_object = variant_object(p_context);
    if (context_object == nullptr) {
        *r_error = "ApplicationContext is no longer valid.";
        return false;
    }

    Variant manager_value = context_object->call("getSystemService", String("notification"));
    *r_error = java_exception(p_wrapper);
    Object *manager = variant_object(manager_value);
    if (!r_error->is_empty() || manager == nullptr) {
        if (r_error->is_empty()) {
            *r_error = String("Android NotificationManager is unavailable (returned Variant type: ") +
                    itos(manager_value.get_type()) + ").";
        }
        return false;
    }

    Variant channel_class_value = p_wrapper->call("wrap", String("android.app.NotificationChannel"));
    *r_error = java_exception(p_wrapper);
    Object *channel_class = variant_object(channel_class_value);
    if (!r_error->is_empty() || channel_class == nullptr) {
        if (r_error->is_empty()) {
            *r_error = "Could not access android.app.NotificationChannel.";
        }
        return false;
    }

    // NotificationManager.IMPORTANCE_DEFAULT = 3.
    Variant channel_value = channel_class->call("NotificationChannel", p_channel_id, p_channel_name, 3);
    *r_error = java_exception(p_wrapper);
    Object *channel = variant_object(channel_value);
    if (!r_error->is_empty() || channel == nullptr) {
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
    Variant context_value;
    if (!get_android_context(&wrapper, &context_value, &error)) {
        UtilityFunctions::push_error(String("GodotNotifications: ") + error);
        return false;
    }

    String title = String(p_notification.get("title", "Notification"));
    String body = String(p_notification.get("body", ""));
    String channel_id = String(p_notification.get("channel", "general"));
    String channel_name = String(p_notification.get("channel_name", channel_id));
    String id_string = String(p_notification.get("id", "notification"));
    String big_text = String(p_notification.get("big_text", ""));
    String subtext = String(p_notification.get("subtext", ""));
    String category = String(p_notification.get("category", ""));
    String summary_text = String(p_notification.get("summary_text", ""));
    bool sound = bool(p_notification.get("sound", true));
    bool auto_cancel = bool(p_notification.get("auto_cancel", true));
    bool show_when = bool(p_notification.get("show_when", true));
    int priority = int(p_notification.get("priority", 0));
    if (priority < -2) priority = -2;
    if (priority > 2) priority = 2;

    if (channel_id.is_empty()) {
        channel_id = "general";
    }
    if (channel_name.is_empty()) {
        channel_name = channel_id;
    }

    if (!create_channel(wrapper, context_value, channel_id, channel_name, &error)) {
        UtilityFunctions::push_error(String("GodotNotifications: ") + error);
        return false;
    }

    Object *context = variant_object(context_value);
    Variant manager_value = context->call("getSystemService", String("notification"));
    error = java_exception(wrapper);
    Object *manager = variant_object(manager_value);
    if (!error.is_empty() || manager == nullptr) {
        UtilityFunctions::push_error(error.is_empty()
                ? String("GodotNotifications: NotificationManager is unavailable (returned Variant type: ") +
                        itos(manager_value.get_type()) + ")."
                : String("GodotNotifications: ") + error);
        return false;
    }

    Variant builder_class_value = wrapper->call("wrap", String("android.app.Notification$Builder"));
    error = java_exception(wrapper);
    Object *builder_class = variant_object(builder_class_value);
    if (!error.is_empty() || builder_class == nullptr) {
        UtilityFunctions::push_error(error.is_empty()
                ? "GodotNotifications: Notification.Builder is unavailable."
                : String("GodotNotifications: ") + error);
        return false;
    }

    // Godot's JavaClassWrapper exposes this nested-class constructor under the
    // exact method name reported by get_java_method_list(): Notification$Builder.
    Variant builder_value = builder_class->call("Notification$Builder", context_value, channel_id);
    error = java_exception(wrapper);
    Object *builder = variant_object(builder_value);
    if (!error.is_empty() || builder == nullptr) {
        UtilityFunctions::push_error(error.is_empty()
                ? String("GodotNotifications: Notification$Builder constructor returned no Java object (Variant type: ") +
                        itos(builder_value.get_type()) + ")."
                : String("GodotNotifications: Could not create Notification.Builder: ") + error);
        return false;
    }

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

    builder->call("setAutoCancel", auto_cancel);
    error = java_exception(wrapper);
    if (!error.is_empty()) {
        UtilityFunctions::push_error(String("GodotNotifications: setAutoCancel failed: ") + error);
        return false;
    }

    builder->call("setShowWhen", show_when);
    error = java_exception(wrapper);
    if (!error.is_empty()) {
        UtilityFunctions::push_error(String("GodotNotifications: setShowWhen failed: ") + error);
        return false;
    }

    // Android Notification priority: MIN=-2, LOW=-1, DEFAULT=0, HIGH=1, MAX=2.
    builder->call("setPriority", priority);
    error = java_exception(wrapper);
    if (!error.is_empty()) {
        UtilityFunctions::push_error(String("GodotNotifications: setPriority failed: ") + error);
        return false;
    }

    if (!subtext.is_empty()) {
        builder->call("setSubText", subtext);
        error = java_exception(wrapper);
        if (!error.is_empty()) {
            UtilityFunctions::push_error(String("GodotNotifications: setSubText failed: ") + error);
            return false;
        }
    }

    if (!category.is_empty()) {
        builder->call("setCategory", category);
        error = java_exception(wrapper);
        if (!error.is_empty()) {
            UtilityFunctions::push_error(String("GodotNotifications: setCategory failed: ") + error);
            return false;
        }
    }

    // Accept either RGB (0xRRGGBB) or ARGB (0xAARRGGBB) values.
    if (p_notification.has("color")) {
        int64_t color_value = int64_t(p_notification.get("color", 0));
        if (color_value >= 0 && color_value <= 0xFFFFFF) {
            color_value |= 0xFF000000LL;
        }
        builder->call("setColor", int32_t(color_value));
        error = java_exception(wrapper);
        if (!error.is_empty()) {
            UtilityFunctions::push_error(String("GodotNotifications: setColor failed: ") + error);
            return false;
        }
    }

    // Use Android's native BigTextStyle so long content expands in the shade.
    if (!big_text.is_empty()) {
        Variant style_class_value = wrapper->call("wrap", String("android.app.Notification$BigTextStyle"));
        error = java_exception(wrapper);
        Object *style_class = variant_object(style_class_value);
        if (!error.is_empty() || style_class == nullptr) {
            UtilityFunctions::push_error(error.is_empty()
                    ? "GodotNotifications: Notification.BigTextStyle is unavailable."
                    : String("GodotNotifications: Could not access Notification.BigTextStyle: ") + error);
            return false;
        }

        // JavaClassWrapper exposes nested-class constructors using the full
        // nested name, just like Notification$Builder.
        Variant style_value = style_class->call("Notification$BigTextStyle");
        error = java_exception(wrapper);
        Object *style = variant_object(style_value);
        if (!error.is_empty() || style == nullptr) {
            UtilityFunctions::push_error(error.is_empty()
                    ? "GodotNotifications: Notification$BigTextStyle constructor returned no Java object."
                    : String("GodotNotifications: Could not create BigTextStyle: ") + error);
            return false;
        }

        style->call("bigText", big_text);
        error = java_exception(wrapper);
        if (!error.is_empty()) {
            UtilityFunctions::push_error(String("GodotNotifications: BigTextStyle.bigText failed: ") + error);
            return false;
        }

        style->call("setBigContentTitle", title);
        error = java_exception(wrapper);
        if (!error.is_empty()) {
            UtilityFunctions::push_error(String("GodotNotifications: BigTextStyle.setBigContentTitle failed: ") + error);
            return false;
        }

        if (!summary_text.is_empty()) {
            style->call("setSummaryText", summary_text);
            error = java_exception(wrapper);
            if (!error.is_empty()) {
                UtilityFunctions::push_error(String("GodotNotifications: BigTextStyle.setSummaryText failed: ") + error);
                return false;
            }
        }

        builder->call("setStyle", style_value);
        error = java_exception(wrapper);
        if (!error.is_empty()) {
            UtilityFunctions::push_error(String("GodotNotifications: Notification.Builder.setStyle failed: ") + error);
            return false;
        }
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
    Object *notification_object = variant_object(notification_value);
    if (!error.is_empty() || notification_object == nullptr) {
        UtilityFunctions::push_error(error.is_empty()
                ? "GodotNotifications: Notification.Builder.build() returned no Java object."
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

    Object *context = variant_object(context_value);
    Variant manager_value = context->call("getSystemService", String("notification"));
    error = java_exception(wrapper);
    Object *manager = variant_object(manager_value);
    if (!error.is_empty() || manager == nullptr) {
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
    Variant context_value;
    if (!get_android_context(&wrapper, &context_value, &error)) {
        UtilityFunctions::push_error(String("GodotNotifications: ") + error);
        return;
    }

    Object *context = variant_object(context_value);
    Variant manager_value = context->call("getSystemService", String("notification"));
    error = java_exception(wrapper);
    Object *manager = variant_object(manager_value);
    if (!error.is_empty() || manager == nullptr) {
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
