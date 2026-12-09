# A Vector2 "position", a list of TestWaypoint with a Vector3 "position",
# and the same data in plain Dictionaries, which the hooks never see.
class_name TestRoute
extends TomlSerializable

var position := Vector2(1, 2)
var waypoints: Array[TestWaypoint] = []
var loose: Array[Dictionary] = []

# The properties the hooks were called with. Excluded, so it is not written.
var hook_calls: Array[StringName] = []


func _toml_exclude_props() -> PackedStringArray:
	return ["hook_calls"]


func _to_toml(property: StringName, value: Variant) -> Variant:
	hook_calls.append(property)
	if property == &"position":
		return Toml.from_vec2(value)
	return null


func _from_toml(property: StringName, value: Variant) -> Variant:
	hook_calls.append(property)
	if property == &"position":
		return Toml.to_vec2(value)
	return null
