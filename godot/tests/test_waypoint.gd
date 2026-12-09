# Has a "position" like TestRoute, but a Vector3 instead of a Vector2.
# Each class's hooks only get the class's own variables, so they don't clash.
class_name TestWaypoint
extends TomlSerializable

var name := ""
var position := Vector3.ZERO


func _to_toml(property: StringName, value: Variant) -> Variant:
	if property == &"position":
		return Toml.from_vec3(value)
	return null


func _from_toml(property: StringName, value: Variant) -> Variant:
	if property == &"position":
		return Toml.to_vec3(value)
	return null
