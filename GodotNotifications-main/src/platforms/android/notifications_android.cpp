#include "notifications_android.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/json.hpp>
#include <godot_cpp/variant/array.hpp>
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

// Decode a bitmap from a real Android filesystem path. user:// paths are
// converted to Godot's writable app-data directory before calling Android.
bool decode_notification_bitmap(Object *p_wrapper, const String &p_path,
        Variant *r_bitmap, String *r_error) {
    String resolved_path = p_path;

    if (resolved_path.begins_with("user://")) {
        ProjectSettings *settings = ProjectSettings::get_singleton();
        if (settings == nullptr) {
            *r_error = "ProjectSettings is unavailable; cannot resolve user:// image path.";
            return false;
        }
        resolved_path = settings->globalize_path(resolved_path);
    } else if (resolved_path.begins_with("res://")) {
        *r_error = "res:// images are inside the exported PCK and cannot be decoded directly by Android BitmapFactory. Copy the image to user:// first, then pass its user:// path.";
        return false;
    } else if (!resolved_path.begins_with("/")) {
        *r_error = "Image path must be an absolute filesystem path or a user:// path.";
        return false;
    }

    Variant factory_class_value = p_wrapper->call("wrap", String("android.graphics.BitmapFactory"));
    *r_error = java_exception(p_wrapper);
    Object *factory_class = variant_object(factory_class_value);
    if (!r_error->is_empty() || factory_class == nullptr) {
        if (r_error->is_empty()) {
            *r_error = "Could not access android.graphics.BitmapFactory.";
        }
        return false;
    }

    Variant bitmap_value = factory_class->call("decodeFile", resolved_path);
    *r_error = java_exception(p_wrapper);
    if (!r_error->is_empty() || variant_object(bitmap_value) == nullptr) {
        if (r_error->is_empty()) {
            *r_error = String("BitmapFactory.decodeFile() could not decode image: ") + resolved_path;
        }
        return false;
    }

    *r_bitmap = bitmap_value;
    return true;
}

// Build an immutable activity PendingIntent that reopens the Godot app and
// carries a small action payload in its launch Intent. This keeps the addon
// Java-free: no custom BroadcastReceiver or Android manifest entry is needed.
bool create_action_pending_intent(Object *p_wrapper, const Variant &p_context,
        const String &p_notification_id, const String &p_action_id,
        int p_request_code, Variant *r_pending_intent, String *r_error) {
    Object *context = variant_object(p_context);
    if (context == nullptr) {
        *r_error = "ApplicationContext is not valid while creating an action.";
        return false;
    }

    Variant package_manager_value = context->call("getPackageManager");
    *r_error = java_exception(p_wrapper);
    Object *package_manager = variant_object(package_manager_value);
    if (!r_error->is_empty() || package_manager == nullptr) {
        if (r_error->is_empty()) *r_error = "Could not obtain Android PackageManager.";
        return false;
    }

    Variant package_name_value = context->call("getPackageName");
    *r_error = java_exception(p_wrapper);
    if (!r_error->is_empty() || package_name_value.get_type() != Variant::STRING) {
        if (r_error->is_empty()) *r_error = "Could not obtain the application package name.";
        return false;
    }

    Variant intent_value = package_manager->call("getLaunchIntentForPackage", String(package_name_value));
    *r_error = java_exception(p_wrapper);
    Object *intent = variant_object(intent_value);
    if (!r_error->is_empty() || intent == nullptr) {
        if (r_error->is_empty()) *r_error = "The application launch Intent is unavailable.";
        return false;
    }

    // NEW_TASK | CLEAR_TOP | SINGLE_TOP. Android will bring the existing Godot
    // activity forward where possible, rather than creating a stack of copies.
    intent->call("addFlags", int32_t(0x34000000));
    *r_error = java_exception(p_wrapper);
    if (!r_error->is_empty()) return false;

    intent->call("putExtra", String("godot_notifications_notification_id"), p_notification_id);
    *r_error = java_exception(p_wrapper);
    if (!r_error->is_empty()) return false;

    intent->call("putExtra", String("godot_notifications_action_id"), p_action_id);
    *r_error = java_exception(p_wrapper);
    if (!r_error->is_empty()) return false;

    Variant pending_class_value = p_wrapper->call("wrap", String("android.app.PendingIntent"));
    *r_error = java_exception(p_wrapper);
    Object *pending_class = variant_object(pending_class_value);
    if (!r_error->is_empty() || pending_class == nullptr) {
        if (r_error->is_empty()) *r_error = "Could not access android.app.PendingIntent.";
        return false;
    }

    // FLAG_UPDATE_CURRENT | FLAG_IMMUTABLE (required by Android 12+).
    Variant pending_value = pending_class->call("getActivity", p_context,
            p_request_code, intent_value, int32_t(0x0C000000));
    *r_error = java_exception(p_wrapper);
    if (!r_error->is_empty() || variant_object(pending_value) == nullptr) {
        if (r_error->is_empty()) *r_error = "PendingIntent.getActivity() returned no Java object.";
        return false;
    }

    *r_pending_intent = pending_value;
    return true;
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

    // Optional large icon shown beside the notification text.
    String large_icon_path = String(p_notification.get("large_icon_path", ""));
    if (!large_icon_path.is_empty()) {
        Variant large_icon_bitmap;
        if (!decode_notification_bitmap(wrapper, large_icon_path, &large_icon_bitmap, &error)) {
            UtilityFunctions::push_error(String("GodotNotifications: large_icon_path: ") + error);
            return false;
        }
        builder->call("setLargeIcon", large_icon_bitmap);
        error = java_exception(wrapper);
        if (!error.is_empty()) {
            UtilityFunctions::push_error(String("GodotNotifications: setLargeIcon failed: ") + error);
            return false;
        }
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

    // Use Android's native BigPictureStyle when an image_path is supplied.
    // This produces an expandable image notification in the system shade.
    String image_path = String(p_notification.get("image_path", ""));
    if (!image_path.is_empty()) {
        Variant picture_bitmap;
        if (!decode_notification_bitmap(wrapper, image_path, &picture_bitmap, &error)) {
            UtilityFunctions::push_error(String("GodotNotifications: image_path: ") + error);
            return false;
        }

        Variant picture_style_class_value = wrapper->call("wrap", String("android.app.Notification$BigPictureStyle"));
        error = java_exception(wrapper);
        Object *picture_style_class = variant_object(picture_style_class_value);
        if (!error.is_empty() || picture_style_class == nullptr) {
            UtilityFunctions::push_error(error.is_empty()
                    ? "GodotNotifications: Notification.BigPictureStyle is unavailable."
                    : String("GodotNotifications: Could not access Notification.BigPictureStyle: ") + error);
            return false;
        }

        Variant picture_style_value = picture_style_class->call("Notification$BigPictureStyle");
        error = java_exception(wrapper);
        Object *picture_style = variant_object(picture_style_value);
        if (!error.is_empty() || picture_style == nullptr) {
            UtilityFunctions::push_error(error.is_empty()
                    ? "GodotNotifications: Notification$BigPictureStyle constructor returned no Java object."
                    : String("GodotNotifications: Could not create BigPictureStyle: ") + error);
            return false;
        }

        picture_style->call("bigPicture", picture_bitmap);
        error = java_exception(wrapper);
        if (!error.is_empty()) {
            UtilityFunctions::push_error(String("GodotNotifications: BigPictureStyle.bigPicture failed: ") + error);
            return false;
        }

        picture_style->call("setBigContentTitle", title);
        error = java_exception(wrapper);
        if (!error.is_empty()) {
            UtilityFunctions::push_error(String("GodotNotifications: BigPictureStyle.setBigContentTitle failed: ") + error);
            return false;
        }

        if (!summary_text.is_empty()) {
            picture_style->call("setSummaryText", summary_text);
            error = java_exception(wrapper);
            if (!error.is_empty()) {
                UtilityFunctions::push_error(String("GodotNotifications: BigPictureStyle.setSummaryText failed: ") + error);
                return false;
            }
        }

        builder->call("setStyle", picture_style_value);
        error = java_exception(wrapper);
        if (!error.is_empty()) {
            UtilityFunctions::push_error(String("GodotNotifications: Notification.Builder.setStyle(BigPictureStyle) failed: ") + error);
            return false;
        }
    }

    // Use Android's native BigTextStyle when no image is supplied.
    if (image_path.is_empty() && !big_text.is_empty()) {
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

    // Tapping the notification itself opens the app and reports action="open".
    Variant content_pending_intent;
    if (!create_action_pending_intent(wrapper, context_value, id_string, "open",
                notification_id_from_string(id_string + ":open"),
                &content_pending_intent, &error)) {
        UtilityFunctions::push_error(String("GodotNotifications: Could not create content PendingIntent: ") + error);
        return false;
    }
    builder->call("setContentIntent", content_pending_intent);
    error = java_exception(wrapper);
    if (!error.is_empty()) {
        UtilityFunctions::push_error(String("GodotNotifications: setContentIntent failed: ") + error);
        return false;
    }

    // Optional action buttons. Each action opens the Godot activity and makes
    // its id available through Notifications.consume_action().
    Array actions = p_notification.get("actions", Array());
    for (int i = 0; i < actions.size(); ++i) {
        if (actions[i].get_type() != Variant::DICTIONARY) {
            UtilityFunctions::push_warning("GodotNotifications: Ignoring an action that is not a Dictionary.");
            continue;
        }

        Dictionary action = actions[i];
        String action_id = String(action.get("id", ""));
        String action_title = String(action.get("title", ""));
        if (action_id.is_empty() || action_title.is_empty()) {
            UtilityFunctions::push_warning("GodotNotifications: Ignoring an action without both 'id' and 'title'.");
            continue;
        }

        String request_key = id_string + ":" + action_id;
        Variant action_pending_intent;
        if (!create_action_pending_intent(wrapper, context_value, id_string, action_id,
                    notification_id_from_string(request_key),
                    &action_pending_intent, &error)) {
            UtilityFunctions::push_error(String("GodotNotifications: Could not create action '") + action_id + "': " + error);
            return false;
        }

        // Legacy addAction(int icon, CharSequence title, PendingIntent) remains
        // available across the Android versions supported by this backend.
        int icon = int(action.get("icon", 0));
        builder->call("addAction", icon, action_title, action_pending_intent);
        error = java_exception(wrapper);
        if (!error.is_empty()) {
            UtilityFunctions::push_error(String("GodotNotifications: Could not add action '") + action_id + "': " + error);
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

Dictionary android_notifications_consume_action() {
    Dictionary result;
#ifndef ANDROID_ENABLED
    return result;
#else
    Engine *engine = Engine::get_singleton();
    if (engine == nullptr || !engine->has_singleton("AndroidRuntime") ||
            !engine->has_singleton("JavaClassWrapper")) {
        return result;
    }

    Object *runtime = engine->get_singleton("AndroidRuntime");
    Object *wrapper = engine->get_singleton("JavaClassWrapper");
    Variant activity_value = runtime->call("getActivity");
    if (!java_exception(wrapper).is_empty()) return result;
    Object *activity = variant_object(activity_value);
    if (activity == nullptr) return result;

    Variant intent_value = activity->call("getIntent");
    if (!java_exception(wrapper).is_empty()) return result;
    Object *intent = variant_object(intent_value);
    if (intent == nullptr) return result;

    const String action_key = "godot_notifications_action_id";
    const String notification_key = "godot_notifications_notification_id";
    Variant has_action_value = intent->call("hasExtra", action_key);
    if (!java_exception(wrapper).is_empty() || !bool(has_action_value)) return result;

    Variant action_value = intent->call("getStringExtra", action_key);
    if (!java_exception(wrapper).is_empty()) return result;
    Variant notification_value = intent->call("getStringExtra", notification_key);
    if (!java_exception(wrapper).is_empty()) return result;

    result["action"] = String(action_value);
    result["id"] = String(notification_value);

    // Consume the extras so polling cannot deliver the same action repeatedly.
    intent->call("removeExtra", action_key);
    java_exception(wrapper);
    intent->call("removeExtra", notification_key);
    java_exception(wrapper);
    return result;
#endif
}

bool android_notifications_can_schedule_exact() {
    Engine *engine = Engine::get_singleton();
    if (engine == nullptr || !engine->has_singleton("GodotNotifications")) return false;
    Object *plugin = engine->get_singleton("GodotNotifications");
    return bool(plugin->call("canScheduleExactAlarms"));
}

bool android_notifications_request_exact_permission() {
    Engine *engine = Engine::get_singleton();
    if (engine == nullptr || !engine->has_singleton("GodotNotifications")) {
        UtilityFunctions::push_error("GodotNotifications: Android companion plugin singleton is unavailable. Enable the GodotNotifications Android export plugin and use Gradle export.");
        return false;
    }
    Object *plugin = engine->get_singleton("GodotNotifications");
    return bool(plugin->call("requestExactAlarmPermission"));
}

bool android_notifications_schedule(const Dictionary &p_notification) {
    Engine *engine = Engine::get_singleton();
    if (engine == nullptr || !engine->has_singleton("GodotNotifications")) {
        UtilityFunctions::push_error("GodotNotifications: Android companion plugin singleton is unavailable. Enable the GodotNotifications Android export plugin and use Gradle export.");
        return false;
    }
    Object *plugin = engine->get_singleton("GodotNotifications");
    Variant result = plugin->call("scheduleNotification", JSON::stringify(p_notification));
    return bool(result);
}

void android_notifications_cancel_all_scheduled() {
    Engine *engine = Engine::get_singleton();
    if (engine != nullptr && engine->has_singleton("GodotNotifications")) {
        engine->get_singleton("GodotNotifications")->call("cancelAllScheduledNotifications");
    }
}

Array android_notifications_get_pending() {
    Array result;
    Engine *engine = Engine::get_singleton();
    if (engine == nullptr || !engine->has_singleton("GodotNotifications")) return result;
    Object *plugin = engine->get_singleton("GodotNotifications");
    Variant raw = plugin->call("getPendingNotifications");
    if (raw.get_type() != Variant::STRING) return result;
    Variant parsed = JSON::parse_string(String(raw));
    if (parsed.get_type() != Variant::DICTIONARY) return result;
    Dictionary items = parsed;
    Array keys = items.keys();
    for (int i = 0; i < keys.size(); i++) {
        Dictionary item = items[keys[i]];
        item["id"] = keys[i];
        result.append(item);
    }
    return result;
}

bool android_notifications_cancel(const String &p_id) {
    Engine *plugin_engine = Engine::get_singleton();
    if (plugin_engine != nullptr && plugin_engine->has_singleton("GodotNotifications")) {
        plugin_engine->get_singleton("GodotNotifications")->call("cancelScheduledNotification", p_id);
    }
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
    android_notifications_cancel_all_scheduled();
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
