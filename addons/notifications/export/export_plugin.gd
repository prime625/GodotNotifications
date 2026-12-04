@tool
extends EditorPlugin

var _android_export_plugin: EditorExportPlugin

func _enter_tree() -> void:
    _android_export_plugin = _NotificationsAndroidExport.new()
    add_export_plugin(_android_export_plugin)

func _exit_tree() -> void:
    if _android_export_plugin:
        remove_export_plugin(_android_export_plugin)
        _android_export_plugin = null

class _NotificationsAndroidExport extends EditorExportPlugin:
    func _supports_platform(platform: EditorExportPlatform) -> bool:
        return platform is EditorExportPlatformAndroid

    func _get_android_libraries(platform: EditorExportPlatform, debug: bool) -> PackedStringArray:
        var suffix := "debug" if debug else "release"
        var aar_path := "notifications-%s.aar" % suffix
        var full_path := "res://addons/notifications/bin/android_plugin/" + aar_path
        if FileAccess.file_exists(full_path):
            return PackedStringArray(["notifications/bin/android_plugin/" + aar_path])
        return PackedStringArray()

    func _get_name() -> String:
        return "GodotNotifications"