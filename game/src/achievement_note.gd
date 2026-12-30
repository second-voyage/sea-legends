class_name AchievementNote
extends PanelContainer
## Says for a moment that an achievement was earned: a slip of paper in the lower right corner, over the game. Several come one after the other.

const STAYS := 5.0  # seconds
const FADES := 0.4

var _waiting: Array[PackedStringArray] = []
var _lines := VBoxContainer.new()
var _head := _line(10, Style.RED)
var _title := _line(16, Style.INK)
var _text := _line(11, Style.PALE)
var _age := INF


func _init() -> void:
	theme = Style.theme()
	texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_theme_stylebox_override("panel", SheetBox.new(Vector2(24, 11)))
	set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_RIGHT)
	grow_horizontal = Control.GROW_DIRECTION_BEGIN
	grow_vertical = Control.GROW_DIRECTION_BEGIN
	offset_right = -14
	offset_bottom = -12
	_lines.add_theme_constant_override("separation", -1)
	_lines.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_lines)
	hide()


func _line(size_: int, color: Color) -> Label:
	var label := Label.new()
	label.add_theme_font_size_override("font_size", size_)
	label.add_theme_color_override("font_color", color)
	_lines.add_child(label)
	return label


func tell(head: String, title: String, text: String) -> void:
	_waiting.append(PackedStringArray([head, title, text]))


func _process(delta: float) -> void:
	_age += delta
	if _age > STAYS:
		visible = not _waiting.is_empty()
		if not visible:
			return
		var next: PackedStringArray = _waiting.pop_front()
		_head.text = next[0]
		_title.text = next[1]
		_text.text = next[2]
		offset_left = offset_right  # as small as the words allow
		offset_top = offset_bottom
		_age = 0
	modulate.a = clampf(minf(_age, STAYS - _age) / FADES, 0, 1)
