extends SceneTree
## Usage: godot --headless --path game -s tests/achievements.gd
## and:   python3 game/tests/fake_launcher.py godot --headless --path game -s tests/achievements.gd
## Needs no original files: the list of achievements, what is kept and told, and with the second command the channel to RecompLauncher.

const TYPES := ["progression", "win", "missable"]

var failures := 0


## In place of the library.
class Stub:
	var deeds := ""
	var said := PackedStringArray()
	var answers := ""

	func take_deeds() -> String:
		var now := deeds
		deeds = ""
		return now

	func launcher_start(_session: String, hello: String) -> void:
		said.append(hello)

	func launcher_send(line: String) -> void:
		said.append(line)

	func launcher_update() -> String:
		var now := answers
		answers = ""
		return now


func check(what: String, ok: bool, detail: Variant = "") -> void:
	print("ok   " if ok else "FAIL ", what, "  ", detail)
	failures += int(not ok)


func _init() -> void:
	_run.call_deferred()  # the autoload is there then


func _run() -> void:
	Achievements.FILE = "user://achievements_test.cfg"
	DirAccess.remove_absolute(Achievements.FILE)
	if OS.get_environment("RL_SESSION"):
		await _channel()
	else:
		_list()
		_kept()
	DirAccess.remove_absolute(Achievements.FILE)
	quit(mini(failures, 1))


func _list() -> void:
	var list: Dictionary = Achievements.LIST
	var all: Array = list.achievements
	var of := func(key: String) -> Array: return all.map(func(one: Dictionary) -> Variant: return one.get(key))
	check("the form of the list", list.format == 1 and list.source == "events" and list.game == "sea-legends")
	check("the numbers never change", of.call("id") == range(1, all.size() + 1).map(func(n: int) -> float: return n), all.size())
	for key: String in ["title", "description", "event"]:
		var values: Array = of.call(key)
		check("each has a %s of its own" % key, values.all(func(text: Variant) -> bool: return text and values.count(text) == 1))
	check("points", of.call("points").all(func(points: float) -> bool: return points in [5.0, 10.0, 25.0, 50.0]))
	check("kinds", of.call("type").all(func(type: Variant) -> bool: return type == null or type in TYPES) and of.call("type").count("win") == 1)
	var source := FileAccess.get_file_as_string(ProjectSettings.globalize_path("res://").path_join("../native/deeds.h"))
	var told := {}
	for found in RegEx.create_from_string("(?:when\\(|tell\\(|\\{ )\"(\\w+)\"").search_all(source):
		told[found.get_string(1)] = true
	var events: Array = of.call("event")
	check("the library tells all of them", events.all(func(event: String) -> bool: return told.has(event)), events.filter(func(event: String) -> bool: return not told.has(event)))
	check("and no others", told.keys().all(func(event: String) -> bool: return event in events), told.keys().filter(func(event: String) -> bool: return event not in events))


func _kept() -> void:
	var game := Stub.new()
	var mine := Achievements.new(game)
	var notes := []
	mine.earned.connect(func(head: String, title: String, text: String) -> void: notes.append([head, title, text]))
	game.deeds = "0 duel\n0 storm\n"
	mine.update()
	check("two at once are two notes", notes == [["Achievement", "En Garde", "Win a sword fight"], ["Achievement", "In the Teeth of the Storm", "Win a battle at sea in a storm"]], notes)
	check("without a launcher nothing is sent", game.said.is_empty())
	notes.clear()
	game.deeds = "1 \n1 duel\n1 storm\n1 archibald\n1 valdes\n1 john\n0 money\n"
	mine.update()
	check("what an older save has is one note", notes == [["Achievements", "3 earned", "In the game you loaded"], ["Achievement", "Deep Pockets", "Own 100,000 coins"]], notes)
	notes.clear()
	game.deeds = "1 \n1 village\n0 money\n0 unknown\n"
	mine.update()
	check("one of it is named, and nothing is told twice", notes == [["Achievement", "Off the Map", "Find the hidden village of the Indians"]], notes)
	check("all of it is kept", Achievements.dates().size() == 7 and Achievements.dates().has("archibald") and not FileAccess.file_exists(Achievements.FILE + ".new"), Achievements.dates().keys())
	var page: Control = load("res://src/achievements_page.gd").new()
	var texts := page.find_children("*", "Label", true, false).map(func(label: Label) -> String: return label.text)
	check("the page counts them", "7 of %d" % Achievements.LIST.achievements.size() in texts, texts)
	page.free()

	OS.set_environment("RL_SESSION", "x")
	notes.clear()
	mine = Achievements.new(game)
	check("a launcher is told of those before", game.said.size() == 8 and '"t":"hello"' in game.said[0] and game.said.slice(1).count(game.said[1]) == 1 and '"earlier":true' in game.said[7], game.said)
	check("it may show the notes itself", not mine.is_quiet)
	game.answers = '{"t":"quiet"}\nno json\n[]\n{"t":"list"}\n'
	mine.update()
	check("then the port does not", mine.is_quiet and '"list_ok"' in game.said[-1])
	OS.unset_environment("RL_SESSION")


## The other end is tests/fake_launcher.py, which checks what comes.
func _channel() -> void:
	var game: Object = ClassDB.instantiate("OriginalGame")
	var mine := Achievements.new(game)
	await _pass(mine, func() -> bool: return mine.is_quiet)
	check("the launcher is heard", mine.is_quiet)
	mine._say({t = "event", name = "duel"})
	mine._say({t = "save_loaded"})
	mine._say({t = "event", name = "treasure_1", earlier = true})
	mine.save_state_used()
	mine._say({t = "event", name = "hang_up"})
	await _pass(mine, func() -> bool: return false, 0.5)
	mine.is_quiet = false
	var slowest := 0
	for n in 500:
		var begin := Time.get_ticks_usec()
		mine._say({t = "event", name = "away_%d" % n})
		mine.update()
		slowest = maxi(slowest, Time.get_ticks_usec() - begin)
	check("nothing waits for it", slowest < 50000, "%d us" % slowest)
	await _pass(mine, func() -> bool: return mine.is_quiet)
	check("it is found again", mine.is_quiet)
	mine._say({t = "event", name = "last"})
	mine.close()
	game.free()


func _pass(mine: Achievements, done: Callable, seconds := 10.0) -> void:
	var end := Time.get_ticks_msec() + int(seconds * 1000)
	while not done.call() and Time.get_ticks_msec() < end:
		mine.update()
		await process_frame
