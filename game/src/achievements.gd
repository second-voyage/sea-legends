class_name Achievements
## What the player has earned. data/achievements.json is the list, in the form RecompLauncher takes; the library tells when one of its events has happened (native/deeds.h).
## What is earned stays, whatever game is loaded or begun. When RecompLauncher has started the port it is told everything too, and shows the notes itself: docs/runtime.md.

signal earned(head: String, title: String, text: String)

static var FILE := Home.file("achievements.cfg")
static var LIST: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://data/achievements.json"))

var is_quiet := false  # RecompLauncher shows the notes
var _game: Object
var _launcher := OS.get_environment("RL_SESSION") != ""
var _had := dates()  # event -> when, in seconds since 1970


## Of everything earned so far.
static func dates() -> Dictionary:
	var file := ConfigFile.new()
	file.load(FILE)
	var all := {}
	for event in file.get_section_keys("earned") if file.has_section("earned") else PackedStringArray():
		all[event] = file.get_value("earned", event)
	return all


func _init(game: Object) -> void:
	_game = game
	if not _launcher:
		return
	_game.launcher_start(OS.get_environment("RL_SESSION"), JSON.stringify({t = "hello", sdk = 1, console = "", memory = false, game = LIST.game, version = Updater.current_version()}, "", false))
	for event: String in _had:
		_say({t = "event", name = event, earlier = true})


## Call often.
func update() -> void:
	var now: Array[Dictionary] = []  # done since the last time
	var before: Array[Dictionary] = []  # and in the game that was loaded
	for line: String in _game.take_deeds().split("\n", false):
		var is_earlier := line.begins_with("1")
		var event := line.substr(2)
		if event.is_empty():
			_say({t = "save_loaded"})
			continue
		_say({t = "event", name = event, earlier = true} if is_earlier else {t = "event", name = event})
		for one: Dictionary in LIST.achievements:
			if one.event == event and not _had.has(event):
				_had[event] = int(Time.get_unix_time_from_system())
				(before if is_earlier else now).append(one)
	if now or before:
		_save()
		if before.size() > 1:
			earned.emit("Achievements", "%d earned" % before.size(), "In the game you loaded")
			before.clear()
		for one in before + now:
			earned.emit("Achievement", one.title, one.description)
	if _launcher:
		for line: String in _game.launcher_update().split("\n", false):
			_hear(line)


## A quick save or autosave was used. RecompLauncher ranks nothing after that.
func save_state_used() -> void:
	_say({t = "casual", reason = "save_state"})


func close() -> void:
	if _launcher:
		_game.launcher_close()


func _say(message: Dictionary) -> void:
	if not _launcher:
		return
	if message.t in ["event", "save_loaded"]:
		message.frame = Engine.get_process_frames()
	_game.launcher_send(JSON.stringify(message, "", false))


func _hear(line: String) -> void:
	var json := JSON.new()
	if json.parse(line) != OK or json.data is not Dictionary:
		return
	match json.data.get("t"):
		"quiet":
			is_quiet = true
		"list":  # rules for the memory of consoles, which there are none of
			_say({t = "list_ok", rules = 0, boards = 0, presence = false})


func _save() -> void:
	var file := ConfigFile.new()
	for event: String in _had:
		file.set_value("earned", event, _had[event])
	if file.save(FILE + ".new") != OK or DirAccess.rename_absolute(FILE + ".new", FILE) != OK:
		push_warning("Could not save the achievements")
