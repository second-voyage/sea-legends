class_name Rooms
## Which places belong to a town, so that the next one can be made ready while the player is still in front of its door (new_places.gd), and those of this town are painted before all others (kept.gd).
## The player's own ROOM.RES has a small program for each room of each town, and one of its lines says which place it is.

const ARCHIVE := "ROOM.RES"
const LINE := "process_scene_number"
const ELSEWHERE := 100

static var here: Array[int] = []  ## the places of the town the player is in, by the numbers of the rooms; the first is the town itself. Empty if none is known.
static var now := -1  ## the place itself, or the last one
static var _towns: Dictionary[int, Array] = {}  # place of the town: as above
static var _read_from := ""


## Takes about 10 ms.
static func prepare(archive: ResArchive) -> void:
	if archive == null or archive.path == _read_from:
		return
	_read_from = archive.path
	here = []
	_towns = {}
	var towns: Dictionary[String, Dictionary] = {}
	for entry in archive.entries:  # as "nevis_03.prg"
		var name_ := entry.name.to_lower().get_basename()
		if entry.descendants or not name_.right(2).is_valid_int() or name_.length() < 4:
			continue
		var text := archive.read(entry).get_string_from_ascii()
		var place := text.get_slice(LINE, text.get_slice_count(LINE) - 1).get_slice("(", 1).to_int() if LINE in text else -1
		towns.get_or_add(name_.left(-3), {})[name_.right(2).to_int()] = place
	for rooms: Dictionary in towns.values():
		if rooms.get(0, -1) < 0:
			continue
		var all: Array[int] = []
		all.resize(rooms.keys().max() + 1)
		all.fill(-1)
		for room: int in rooms:
			all[room] = rooms[room]
		_towns[all[0]] = all


## The player is in this place now.
static func enter(place: int) -> void:
	now = place
	if _towns.has(place):
		here.assign(_towns[place])
	elif place not in here:
		here = []


## The place of a room of this town, or -1.
static func place_of(room: int) -> int:
	return here[room] if room >= 0 and room < here.size() else -1


## How soon the player may be in another place: 0 for the same, ELSEWHERE and more if it is not in this town.
static func way(from: int, to: int) -> int:
	if from == to:
		return 0
	return here.find(to) + 1 if to in here and from in here else ELSEWHERE + absi(from - to)
