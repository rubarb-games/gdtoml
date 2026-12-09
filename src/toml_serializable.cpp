#include "toml_serializable.h"

#include "godot_cpp/classes/script.hpp"
#include "godot_cpp/core/class_db.hpp"

void TomlSerializable::_bind_methods() {
    GDVIRTUAL_BIND(_toml_exclude_props);
    GDVIRTUAL_BIND(_to_toml, "property", "value");
    GDVIRTUAL_BIND(_from_toml, "property", "value");
}

PackedStringArray TomlSerializable::get_excluded_props() const {
    PackedStringArray props;
    GDVIRTUAL_CALL(_toml_exclude_props, props);
    return props;
}

Variant TomlSerializable::call_to_toml(const StringName& p_property, const Variant& p_value) const {
    Variant converted;
    GDVIRTUAL_CALL(_to_toml, p_property, p_value, converted);
    return converted;
}

Variant TomlSerializable::call_from_toml(const StringName& p_property, const Variant& p_value) const {
    Variant converted;
    GDVIRTUAL_CALL(_from_toml, p_property, p_value, converted);
    return converted;
}

String TomlSerializable::get_type_name() const {
    Ref<Script> script = get_script();
    if (script.is_valid() && !script->get_global_name().is_empty()) {
        return script->get_global_name();
    }
    return get_class();
}
