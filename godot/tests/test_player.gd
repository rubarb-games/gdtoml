# Uses every kind of variable TomlSerializable handles.
class_name TestPlayer
extends TomlSerializable

const MAX_HEALTH := 100   # constants are not written
static var created := 0   # static variables are not written

# Supported types
var name := "Bernard"
var health := 100
var speed := 2.5
var alive := true
var tag: StringName = &"hero"
@export var exported := 1.0

# Nested TomlSerializable objects
var weapon: TestWeapon            # null until set, created from its class_name when read
var offhand := TestWeapon.new()   # an existing object, filled when read
var inventory: Array[TestItem] = []
var by_slot: Dictionary[String, TestItem] = {}

# Typed and untyped containers
var scores: Array[int] = []
var levels: Dictionary[int, String] = {}
var packed := PackedInt32Array()
var names := PackedStringArray()
var stats := {}
var anything

# Not supported by TOML, converted by the hooks below
var position := Vector2(1, 2)
var waypoints: Array[Vector2] = []

# Not supported by TOML, and no hook: skipped
var color := Color.RED

# Null objects are left out
var target: Node

# Excluded by _toml_exclude_props
var cache := 42


func _toml_exclude_props() -> PackedStringArray:
	return ["cache"]


func _to_toml(property: StringName, value: Variant) -> Variant:
	match property:
		&"position":
			return Toml.from_vec2(value)
		&"waypoints":
			var points: Array = []
			for point: Vector2 in value:
				points.append(Toml.from_vec2(point))
			return points
	return null


func _from_toml(property: StringName, value: Variant) -> Variant:
	match property:
		&"position":
			return Toml.to_vec2(value)
		&"waypoints":
			var points: Array[Vector2] = []
			for point: Array in value:
				points.append(Toml.to_vec2(point))
			return points
	return null
