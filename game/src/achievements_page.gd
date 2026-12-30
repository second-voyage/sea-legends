class_name AchievementsPage
extends Sheet
## The list of achievements: those the player has are in ink with a stud before them, the others paler.


func _init() -> void:
	super(Vector2(438, 580))
	var had := Achievements.dates()
	var list: Array = Achievements.LIST.achievements
	add_title("Achievements")
	var count := Label.new()
	count.text = "%d of %d" % [list.filter(func(one: Dictionary) -> bool: return had.has(one.event)).size(), list.size()]
	count.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	count.add_theme_font_size_override("font_size", 13)
	count.add_theme_color_override("font_color", Style.PALE)
	column.add_child(count)
	column.add_theme_constant_override("separation", 6)
	var text := RichTextLabel.new()
	text.size_flags_vertical = Control.SIZE_EXPAND_FILL
	text.focus_mode = Control.FOCUS_ALL  # the arrows move it
	text.add_theme_constant_override("table_v_separation", 9)
	text.add_theme_constant_override("table_h_separation", 0)
	column.add_child(text)
	var stud := Style.mark(Style.RED, true)
	text.push_table(2)
	text.set_table_column_expand(1, true)
	for one: Dictionary in list:
		text.push_cell()
		text.set_cell_padding(Rect2(2, 0, 9, 0))
		text.add_image(stud, 9, 9, Color.WHITE if had.has(one.event) else Color.TRANSPARENT)
		text.pop()
		text.push_cell()
		text.push_color(Style.INK if had.has(one.event) else Color(Style.PALE, 0.8))
		text.push_font_size(15)
		text.add_text(one.title + "\n")
		text.pop()
		text.pop()
		text.push_color(Style.PALE if had.has(one.event) else Color(Style.PALE, 0.8))
		text.push_font_size(12)
		text.add_text(one.description)
		text.pop()
		text.pop()
		text.pop()
	text.pop()
	add_choice("Done", closed.emit, 19, 42)
	text.grab_focus.call_deferred()
