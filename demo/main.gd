extends Control

func _ready() -> void:
    var info := Label.new()
    info.text = "GodotNotifications scaffold\nBackend implementation is the next stage."
    info.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
    info.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
    info.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
    add_child(info)