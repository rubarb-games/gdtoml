#pragma once

#include "godot_cpp/classes/ref_counted.hpp"
#include "godot_cpp/classes/wrapped.hpp"
#include "godot_cpp/core/gdvirtual.gen.inc"
#include "godot_cpp/variant/packed_string_array.hpp"
#include "godot_cpp/variant/string_name.hpp"
#include "godot_cpp/variant/variant.hpp"

using namespace godot;

// Base class for objects that TomlWriter.set_instance writes, and that
// TomlReader.get_instance and fill_instance read. Inherit from it in GDScript:
//
//     class_name Player
//     extends TomlSerializable
//
// Every script variable is written and read, including @export variables.
// Three optional methods can be overridden in GDScript:
//
//     _toml_exclude_props() -> PackedStringArray
//         Names of variables that are not written or read.
//     _to_toml(property: StringName, value: Variant) -> Variant
//         Called when writing a value TOML cannot store, like a Vector2.
//         Return a value TOML can store, or null to leave the property out.
//     _from_toml(property: StringName, value: Variant) -> Variant
//         Called when a TOML value does not match the type of the variable.
//         Return the converted value, or null to keep the current value.
class TomlSerializable : public RefCounted {
    GDCLASS(TomlSerializable, RefCounted)

protected:
    static void _bind_methods();

    GDVIRTUAL0RC(PackedStringArray, _toml_exclude_props)
    GDVIRTUAL2RC(Variant, _to_toml, StringName, Variant)
    GDVIRTUAL2RC(Variant, _from_toml, StringName, Variant)

public:
    // True while the object is being written. Used to detect reference
    // cycles, like two objects that refer to each other.
    bool is_being_written = false;

    // These call the GDScript methods above. They return an empty array or
    // null when the method is not implemented.
    PackedStringArray get_excluded_props() const;
    Variant call_to_toml(const StringName& p_property, const Variant& p_value) const;
    Variant call_from_toml(const StringName& p_property, const Variant& p_value) const;

    // The class_name of the script, like "Player", for log messages.
    // Falls back to "TomlSerializable".
    String get_type_name() const;
};
