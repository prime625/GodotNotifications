@tool
extends EditorPlugin

var _export_plugin: _NotificationsAndroidExport

func _enter_tree() -> void:
    _export_plugin = _NotificationsAndroidExport.new()
    add_export_plugin(_export_plugin)

func _exit_tree() -> void:
    if _export_plugin:
        remove_export_plugin(_export_plugin)
        _export_plugin = null


class _NotificationsAndroidExport extends EditorExportPlugin:
    func _get_name() -> String:
        return "GodotNotifications"

    func _supports_platform(platform: EditorExportPlatform) -> bool:
        return platform is EditorExportPlatformAndroid

    func _get_android_libraries(platform: EditorExportPlatform, debug: bool) -> PackedStringArray:
        var aar := "res://addons/notifications/android/godot-notifications.aar"
        if FileAccess.file_exists(aar):
            return PackedStringArray([aar])

        push_error(
            "GodotNotifications: Android plugin AAR is missing at " + aar +
            ". Re-download the complete Android addon artifact."
        )
        return PackedStringArray()

    # Inject plugin discovery metadata into the final app manifest.
    func _get_android_manifest_application_element_contents(
        platform: EditorExportPlatform, debug: bool
    ) -> String:
        return """
        <meta-data
            android:name="org.godotengine.plugin.v2.GodotNotifications"
            android:value="org.godotengine.plugin.notifications.GodotNotificationsPlugin" />
        """

    func _get_android_manifest_element_contents(platform: EditorExportPlatform, debug: bool) -> String:
        return '<uses-permission android:name="android.permission.POST_NOTIFICATIONS" />'
