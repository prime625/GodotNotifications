@tool
extends EditorPlugin

var _export_plugin: EditorExportPlugin

func _enter_tree() -> void:
    _export_plugin = _NotificationsAndroidExport.new()
    add_export_plugin(_export_plugin)

func _exit_tree() -> void:
    if _export_plugin:
        remove_export_plugin(_export_plugin)
        _export_plugin = null


class _NotificationsAndroidExport extends EditorExportPlugin:
    func _supports_platform(platform: EditorExportPlatform) -> bool:
        return platform is EditorExportPlatformAndroid

    func _get_android_libraries(platform: EditorExportPlatform, debug: bool) -> PackedStringArray:
        var aar := "res://addons/notifications/android/godot-notifications.aar"
        if FileAccess.file_exists(aar):
            return PackedStringArray([aar])
        return PackedStringArray()

    func _get_android_manifest_element_contents(platform: EditorExportPlatform, debug: bool) -> String:
        # Android 13+ requires runtime permission before posting notifications.
        return '<uses-permission android:name="android.permission.POST_NOTIFICATIONS" />'

    func _get_android_manifest_application_element_contents(platform: EditorExportPlatform, debug: bool) -> String:
        return ""