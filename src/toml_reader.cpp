#include "toml_reader.h"
#include "godot_cpp/variant/char_string.hpp"
#include "toml++/impl/forward_declarations.hpp"
#include "toml++/impl/node_view.hpp"
#include <cstdint>

#include "toml++/impl/parse_error.hpp"
#include "utils.h"

#include "godot_cpp/classes/project_settings.hpp"
#include "godot_cpp/classes/resource_loader.hpp"
#include "godot_cpp/classes/script.hpp"

#include <climits>

// Helpers for reading TomlSerializable instances.
namespace {

// How a TOML value was converted to a Godot value.
enum class ApplyResult {
    APPLIED,  // The value was converted.
    PARTIAL,  // The value was converted, but some values inside it were left out.
    MISMATCH, // The TOML value does not match the Godot type.
};

bool fill_from_table(const toml::table& table, TomlSerializable& instance, const std::string& path, bool log_enabled);

// Creates an object from a script, like Player.new() in GDScript.
// Returns null when the script cannot be created without arguments, or
// does not extend TomlSerializable.
Ref<TomlSerializable> create_instance(const Variant& script) {
    Object* script_object = script;
    if (script_object == nullptr) {
        return {};
    }

    Variant created = script_object->call("new");
    Ref<TomlSerializable> instance = created;
    return instance;
}

// Finds a script with a class_name, like "Player", in the project.
// Returns null when there is no such class.
Variant find_script_class(const StringName& class_name) {
    if (class_name.is_empty()) {
        return {};
    }

    TypedArray<Dictionary> classes = ProjectSettings::get_singleton()->get_global_class_list();
    for (int64_t i = 0; i < classes.size(); ++i) {
        Dictionary info = classes[i];
        StringName name = info["class"];
        if (name == class_name) {
            String path = info["path"];
            return ResourceLoader::get_singleton()->load(path);
        }
    }

    return {};
}

// The type of a variable, for log messages, like "int", "Vector2",
// "Array[Item]" or "Weapon".
std::string describe_property_type(const Dictionary& property) {
    int64_t type = property["type"];
    int64_t hint = property["hint"];
    String class_name = property["class_name"];
    String hint_string = property["hint_string"];

    if (type == Variant::OBJECT && !class_name.is_empty()) {
        return utils::to_str(class_name);
    }
    if (type == Variant::ARRAY && hint == PROPERTY_HINT_ARRAY_TYPE) {
        return "Array[" + utils::to_str(hint_string) + "]";
    }
    if (type == Variant::DICTIONARY && hint == PROPERTY_HINT_DICTIONARY_TYPE) {
        return "Dictionary[" + utils::to_str(hint_string.replace(";", ", ")) + "]";
    }
    return utils::to_str(Variant::get_type_name(static_cast<Variant::Type>(type)));
}

// Converts a TOML key to the key type of a typed Dictionary. TOML keys are
// always strings, so Dictionary[int, ...] keys must be written as "1", "2".
bool convert_key(const std::string& key, int64_t type, Variant& r_key) {
    String text = utils::to_string(key);

    switch (type) {
        case Variant::NIL:
        case Variant::STRING:
            r_key = text;
            return true;

        case Variant::STRING_NAME:
            r_key = StringName(text);
            return true;

        case Variant::INT:
            if (!text.is_valid_int()) {
                return false;
            }
            r_key = text.to_int();
            return true;

        case Variant::FLOAT:
            if (!text.is_valid_float()) {
                return false;
            }
            r_key = text.to_float();
            return true;

        default:
            return false;
    }
}

// Whether every element of a TOML array can go into a packed array of the
// given type. Ints must fit in 32 bits for PackedInt32Array.
bool fits_packed_array(const toml::array& array, int64_t type) {
    for (auto&& element : array) {
        switch (type) {
            case Variant::PACKED_INT32_ARRAY: {
                const toml::value<int64_t>* value = element.as_integer();
                if (value == nullptr || value->get() < INT32_MIN || value->get() > INT32_MAX) {
                    return false;
                }
                break;
            }

            case Variant::PACKED_INT64_ARRAY:
                if (!element.is_integer()) {
                    return false;
                }
                break;

            case Variant::PACKED_FLOAT32_ARRAY:
            case Variant::PACKED_FLOAT64_ARRAY:
                if (!element.is_floating_point()) {
                    return false;
                }
                break;

            case Variant::PACKED_STRING_ARRAY:
                if (!element.is_string()) {
                    return false;
                }
                break;

            default:
                return false;
        }
    }
    return true;
}

// Converts a TOML value to a Godot value of the given Variant::Type. The
// types match strictly, like in the get_ functions: a TOML int is not
// converted to a float.
// - current is the variable's current value. For arrays and dictionaries it
//   tells whether they are typed, like Array[int]. For objects, it is the
//   object to fill. When it is null, a new object is created from script.
// - path is only used for log messages.
ApplyResult convert_value(const toml::node& node, int64_t type, const Variant& script, const Variant& current, Variant& r_value, const std::string& path, bool log_enabled) {
    switch (type) {
        case Variant::NIL:
            // An untyped variable takes any value.
            r_value = utils::to_variant(node);
            return ApplyResult::APPLIED;

        case Variant::BOOL:
            if (!node.is_boolean()) {
                return ApplyResult::MISMATCH;
            }
            r_value = node.as_boolean()->get();
            return ApplyResult::APPLIED;

        case Variant::INT:
            if (!node.is_integer()) {
                return ApplyResult::MISMATCH;
            }
            r_value = node.as_integer()->get();
            return ApplyResult::APPLIED;

        case Variant::FLOAT:
            if (!node.is_floating_point()) {
                return ApplyResult::MISMATCH;
            }
            r_value = node.as_floating_point()->get();
            return ApplyResult::APPLIED;

        case Variant::STRING:
            if (!node.is_string()) {
                return ApplyResult::MISMATCH;
            }
            r_value = utils::to_string(node.as_string()->get());
            return ApplyResult::APPLIED;

        case Variant::STRING_NAME:
            if (!node.is_string()) {
                return ApplyResult::MISMATCH;
            }
            r_value = StringName(utils::to_string(node.as_string()->get()));
            return ApplyResult::APPLIED;

        case Variant::ARRAY: {
            const toml::array* toml_array = node.as_array();
            if (toml_array == nullptr) {
                return ApplyResult::MISMATCH;
            }

            Array current_array = current;
            int64_t element_type = current_array.get_typed_builtin();
            if (element_type == Variant::NIL) {
                r_value = utils::to_array(*toml_array);
                return ApplyResult::APPLIED;
            }

            // Like Array[Vector2]: let the _from_toml hook convert it.
            if (!utils::is_storable_type(element_type)) {
                return ApplyResult::MISMATCH;
            }

            Variant element_script = current_array.get_typed_script();
            Array elements;
            bool partial = false;

            for (size_t i = 0; i < toml_array->size(); ++i) {
                const toml::node& element_node = (*toml_array)[i];
                std::string element_path = fmt::format("{}[{}]", path, i);
                Variant element;

                ApplyResult result = convert_value(element_node, element_type, element_script, Variant(), element, element_path, log_enabled);
                if (result == ApplyResult::MISMATCH) {
                    partial = true;
                    if (log_enabled) {
                        utils::log_reader("Skipped '{}': a TOML {} cannot be read as {}.", element_path, utils::type_name(element_node.type()), utils::to_str(Variant::get_type_name(static_cast<Variant::Type>(element_type))));
                    }
                    continue;
                }
                if (result == ApplyResult::PARTIAL) {
                    partial = true;
                }
                elements.append(element);
            }

            r_value = Array(elements, element_type, current_array.get_typed_class_name(), element_script);
            return partial ? ApplyResult::PARTIAL : ApplyResult::APPLIED;
        }

        case Variant::DICTIONARY: {
            const toml::table* toml_table = node.as_table();
            if (toml_table == nullptr) {
                return ApplyResult::MISMATCH;
            }

            Dictionary current_dictionary = current;
            int64_t key_type = current_dictionary.get_typed_key_builtin();
            int64_t value_type = current_dictionary.get_typed_value_builtin();
            if (key_type == Variant::NIL && value_type == Variant::NIL) {
                r_value = utils::to_dictionary(*toml_table);
                return ApplyResult::APPLIED;
            }

            // Like Dictionary[String, Vector2]: let the _from_toml hook convert it.
            bool key_supported = key_type == Variant::NIL || utils::is_supported_key(static_cast<Variant::Type>(key_type));
            if (!key_supported || !utils::is_storable_type(value_type)) {
                return ApplyResult::MISMATCH;
            }

            Variant value_script = current_dictionary.get_typed_value_script();
            Dictionary entries;
            bool partial = false;

            for (auto&& [key, value_node] : *toml_table) {
                const std::string key_str(key.str());
                std::string entry_path = utils::join_path(path, key_str);

                Variant entry_key;
                if (!convert_key(key_str, key_type, entry_key)) {
                    partial = true;
                    if (log_enabled) {
                        utils::log_reader("Skipped '{}': the key cannot be read as {}.", entry_path, utils::to_str(Variant::get_type_name(static_cast<Variant::Type>(key_type))));
                    }
                    continue;
                }

                Variant entry;
                ApplyResult result = convert_value(value_node, value_type, value_script, Variant(), entry, entry_path, log_enabled);
                if (result == ApplyResult::MISMATCH) {
                    partial = true;
                    if (log_enabled) {
                        utils::log_reader("Skipped '{}': a TOML {} cannot be read as {}.", entry_path, utils::type_name(value_node.type()), utils::to_str(Variant::get_type_name(static_cast<Variant::Type>(value_type))));
                    }
                    continue;
                }
                if (result == ApplyResult::PARTIAL) {
                    partial = true;
                }
                entries[entry_key] = entry;
            }

            r_value = Dictionary(entries,
                key_type, current_dictionary.get_typed_key_class_name(), current_dictionary.get_typed_key_script(),
                value_type, current_dictionary.get_typed_value_class_name(), value_script);
            return partial ? ApplyResult::PARTIAL : ApplyResult::APPLIED;
        }

        case Variant::OBJECT: {
            const toml::table* toml_table = node.as_table();
            if (toml_table == nullptr) {
                return ApplyResult::MISMATCH;
            }

            // Fill the existing object, or create a new one.
            Ref<TomlSerializable> instance = current;
            if (instance.is_null()) {
                instance = create_instance(script);
            }
            if (instance.is_null()) {
                return ApplyResult::MISMATCH;
            }

            bool complete = fill_from_table(*toml_table, *instance.ptr(), path, log_enabled);
            r_value = instance;
            return complete ? ApplyResult::APPLIED : ApplyResult::PARTIAL;
        }

        case Variant::PACKED_INT32_ARRAY:
        case Variant::PACKED_INT64_ARRAY:
        case Variant::PACKED_FLOAT32_ARRAY:
        case Variant::PACKED_FLOAT64_ARRAY:
        case Variant::PACKED_STRING_ARRAY: {
            const toml::array* toml_array = node.as_array();
            if (toml_array == nullptr || !fits_packed_array(*toml_array, type)) {
                return ApplyResult::MISMATCH;
            }

            Array elements = utils::to_array(*toml_array);
            switch (type) {
                case Variant::PACKED_INT32_ARRAY:   r_value = PackedInt32Array(elements); break;
                case Variant::PACKED_INT64_ARRAY:   r_value = PackedInt64Array(elements); break;
                case Variant::PACKED_FLOAT32_ARRAY: r_value = PackedFloat32Array(elements); break;
                case Variant::PACKED_FLOAT64_ARRAY: r_value = PackedFloat64Array(elements); break;
                default:                            r_value = PackedStringArray(elements); break;
            }
            return ApplyResult::APPLIED;
        }

        default:
            // Types TOML has no equivalent for, like Vector2 or Color.
            return ApplyResult::MISMATCH;
    }
}

// Sets the script variables of an instance from a TOML table.
// - Variables missing from the table keep their current value.
// - Values that do not match the variable's type are passed to the
//   _from_toml() hook. When the hook is missing or returns null, the
//   variable keeps its current value and it is logged.
// - Keys in the table that are not variables of the instance are logged.
// Returns false when a value could not be read, fully or partly.
bool fill_from_table(const toml::table& table, TomlSerializable& instance, const std::string& path, bool log_enabled) {
    PackedStringArray excluded = instance.get_excluded_props();
    TypedArray<Dictionary> properties = instance.get_property_list();
    PackedStringArray names; // all script variables, to find unknown keys
    bool complete = true;

    for (int64_t i = 0; i < properties.size(); ++i) {
        Dictionary property = properties[i];
        if (!utils::is_script_variable(property)) {
            continue;
        }

        String name = property["name"];
        names.append(name);
        if (excluded.has(name)) {
            continue;
        }

        std::string key = utils::to_str(name);
        const toml::node* node = table.get(key);
        if (node == nullptr) {
            continue;
        }

        std::string property_path = utils::join_path(path, key);
        int64_t type = property["type"];
        Variant current = instance.get(name);

        // A null object variable, like "var weapon: Weapon", is created from
        // its class_name.
        Variant script;
        if (type == Variant::OBJECT && Ref<TomlSerializable>(current).is_null()) {
            script = find_script_class(property["class_name"]);
        }

        Variant value;
        ApplyResult result = convert_value(*node, type, script, current, value, property_path, log_enabled);

        if (result == ApplyResult::MISMATCH) {
            value = instance.call_from_toml(name, utils::to_variant(*node));
            if (value.get_type() == Variant::NIL) {
                complete = false;
                if (log_enabled) {
                    utils::log_reader("Could not read '{}': a TOML {} cannot be read as {}. Convert it in {}._from_toml().", property_path, utils::type_name(node->type()), describe_property_type(property), utils::to_str(instance.get_type_name()));
                }
                continue;
            }
        } else if (result == ApplyResult::PARTIAL) {
            complete = false;
        }

        instance.set(name, value);
    }

    if (log_enabled) {
        for (auto&& [key, value] : table) {
            if (!names.has(utils::to_string(key.str()))) {
                utils::log_reader("Ignored '{}': {} has no variable with that name.", utils::join_path(path, std::string(key.str())), utils::to_str(instance.get_type_name()));
            }
        }
    }

    return complete;
}

} // namespace

void TomlReader::_bind_methods() {
    godot::ClassDB::bind_method(D_METHOD("try_parse", "content"), &TomlReader::try_parse);
    godot::ClassDB::bind_method(D_METHOD("enable_log", "value"), &TomlReader::enable_log);
    godot::ClassDB::bind_method(D_METHOD("exists", "path"), &TomlReader::exists);

    godot::ClassDB::bind_method(D_METHOD("get_string", "path", "default"), &TomlReader::get_string, DEFVAL(""));
    godot::ClassDB::bind_method(D_METHOD("get_string_arr", "path", "default"), &TomlReader::get_string_arr, DEFVAL(TypedArray<String>{}));

    godot::ClassDB::bind_method(D_METHOD("get_int", "path", "default"), &TomlReader::get_int, DEFVAL(0));
    godot::ClassDB::bind_method(D_METHOD("get_int_arr", "path", "default"), &TomlReader::get_int_arr, DEFVAL(TypedArray<int64_t>{}));

    godot::ClassDB::bind_method(D_METHOD("get_float", "path", "default"), &TomlReader::get_float, DEFVAL(0.0));
    godot::ClassDB::bind_method(D_METHOD("get_float_arr", "path", "default"), &TomlReader::get_float_arr, DEFVAL(TypedArray<double>{}));

    godot::ClassDB::bind_method(D_METHOD("get_bool", "path", "default"), &TomlReader::get_bool, DEFVAL(false));
    godot::ClassDB::bind_method(D_METHOD("get_bool_arr", "path", "default"), &TomlReader::get_bool_arr, DEFVAL(TypedArray<bool>{}));

    godot::ClassDB::bind_method(D_METHOD("get_array", "path", "default"), &TomlReader::get_array, DEFVAL(Array{}));

    godot::ClassDB::bind_method(D_METHOD("get_table", "path", "default"), &TomlReader::get_table, DEFVAL(Dictionary{}));
    godot::ClassDB::bind_method(D_METHOD("get_table_keys", "path", "default"), &TomlReader::get_table_keys, DEFVAL(TypedArray<String>{}));

    godot::ClassDB::bind_method(D_METHOD("fill_instance", "path", "instance"), &TomlReader::fill_instance);
    godot::ClassDB::bind_method(D_METHOD("get_instance", "path", "script"), &TomlReader::get_instance);
}

void TomlReader::enable_log(bool val) {
    log_enabled = val;
}

bool TomlReader::try_parse(const String& p_content) {
    doc.clear();
    has_doc = false;

    CharString utf8 = p_content.utf8();
    toml::parse_result result = toml::parse(std::string_view(utf8.get_data(), utf8.length()));

    if (!result) {
        if (log_enabled) {
            const toml::parse_error& err = result.error();
            utils::log_reader("Could not parse content at line {}, column {}: {}", err.source().begin.line, err.source().begin.column, err.description());
        }
        return false;
    }

    doc = std::move(result).table();
    has_doc = true;
    return true;
}

bool TomlReader::exists(const String& p_path) const {
    if (!has_doc) {
        return false;
    }

    // An empty path means the root table, which always exists.
    const std::string path = utils::to_str(p_path);
    if (path.empty()) {
        return true;
    }

    if (doc.at_path(path).type() == toml::node_type::none) {
        if (log_enabled) {
            utils::log_reader("TOML document does not contain path '{}'.", path);
        }
        return false;
    }

    return true;
}

// String

String TomlReader::get_string(const String& p_path, const String& p_default) const {
    if (!has_doc) {
        return p_default;
    }

    const std::string path = utils::to_str(p_path);
    toml::node_view<const toml::node> node = doc.at_path(path);

    if (!node) {
        if (log_enabled) {
            utils::log_reader("Path '{}' was not found.", path);
        }
        return p_default;
    }

    const toml::value<std::string>* s = node.as_string();
    return s ? utils::to_string(s->get()) : p_default;
}

TypedArray<String> TomlReader::get_string_arr(const String& p_path, const TypedArray<String>& p_default) const {
    if (!has_doc) {
        return p_default;
    }

    const std::string path = utils::to_str(p_path);
    toml::node_view<const toml::node> node = doc.at_path(path);

    if (!node) {
        if (log_enabled) {
            utils::log_reader("Path '{}' was not found.", path);
        }
        return p_default;
    }

    if (node.type() != toml::node_type::array) {
        if (log_enabled) {
            utils::log_reader("Path '{}' was found, but it's not an array.", path);
        }
        return p_default;
    }
    
    TypedArray<String> array = {};
    for (auto&& elm : *node.as_array()) {
        const toml::value<std::string>* s = elm.as_string();
        
        if (s == nullptr) {
            if (log_enabled) {
                utils::log_reader("Value at node is '{}'. Expected a string. Value is ignored.", utils::type_name(elm.type()));
            }
            continue;
        }

        array.append(utils::to_string(s->get()));
    }

    return array;
}

// int

int64_t TomlReader::get_int(const String& p_path, int64_t p_default) const {
    if (!has_doc) {
        return p_default;
    }

    return get_value(utils::to_str(p_path), p_default);
}

TypedArray<int64_t> TomlReader::get_int_arr(const String& p_path, const TypedArray<int64_t>& p_default) const {
    if (!has_doc) {
        return p_default;
    }

    const std::string path = utils::to_str(p_path);
    toml::node_view<const toml::node> node = doc.at_path(path);

    if (!node) {
        if (log_enabled) {
            utils::log_reader("Path '{}' was not found.", path);
        }
        return p_default;
    }

    if (node.type() != toml::node_type::array) {
        if (log_enabled) {
            utils::log_reader("Path '{}' was found, but it's not an array.", path);
        }
        return p_default;
    }
    
    TypedArray<int64_t> array = {};
    for (auto&& elm : *node.as_array()) {
        const toml::value<int64_t>* i = elm.as_integer();

        if (i == nullptr) {
            if (log_enabled) {
                utils::log_reader("Value at node is '{}'. Expected an int. Value is ignored.", utils::type_name(elm.type()));
            }
            continue;
        }

        array.append(i->get());
    }

    return array;
}

// float

double TomlReader::get_float(const String& p_path, double p_default) const {
    if (!has_doc) {
        return p_default;
    }

    return get_value(utils::to_str(p_path), p_default);
}

TypedArray<double> TomlReader::get_float_arr(const String& p_path, const TypedArray<double>& p_default) const {
    if (!has_doc) {
        return p_default;
    }

    const std::string path = utils::to_str(p_path);
    toml::node_view<const toml::node> node = doc.at_path(path);

    if (!node) {
        if (log_enabled) {
            utils::log_reader("Path '{}' was not found.", path);
        }
        return p_default;
    }

    if (node.type() != toml::node_type::array) {
        if (log_enabled) {
            utils::log_reader("Path '{}' was found, but it's not an array.", path);
        }
        return p_default;
    }
    
    TypedArray<double> array = {};
    for (auto&& elm : *node.as_array()) {
        const toml::value<double>* f = elm.as_floating_point();
        
        if (f == nullptr) {
            if (log_enabled) {
                utils::log_reader("Value at node is '{}'. Expected a float. Value is ignored.", utils::type_name(elm.type()));
            }
            continue;
        }

        array.append(f->get());
    }

    return array;
}

// bool

bool TomlReader::get_bool(const String& p_path, bool p_default) const {
    if (!has_doc) {
        return p_default;
    }

    return get_value(utils::to_str(p_path), p_default);
}

TypedArray<bool> TomlReader::get_bool_arr(const String& p_path, const TypedArray<bool>& p_default) const {
    if (!has_doc) {
        return p_default;
    }

    const std::string path = utils::to_str(p_path);
    toml::node_view<const toml::node> node = doc.at_path(path);

    if (!node) {
        if (log_enabled) {
            utils::log_reader("Path '{}' was not found.", path);
        }
        return p_default;
    }

    if (node.type() != toml::node_type::array) {
        if (log_enabled) {
            utils::log_reader("Path '{}' was found, but it's not an array.", path);
        }
        return p_default;
    }
    
    TypedArray<bool> array = {};
    for (auto&& elm : *node.as_array()) {
        const toml::value<bool>* b = elm.as_boolean();

        if (b == nullptr) {
            if (log_enabled) {
                utils::log_reader("Value at node is '{}'. Expected a bool. Value is ignored.", utils::type_name(elm.type()));
            }
            continue;
        }

        array.append(b->get());
    }

    return array;
}

// array

Array TomlReader::get_array(const String& p_path, const Array& p_default) const {
    if (!has_doc) {
        return p_default;
    }

    const std::string path = utils::to_str(p_path);
    toml::node_view<const toml::node> node = doc.at_path(path);

    if (!node) {
        if (log_enabled) {
            utils::log_reader("Path '{}' was not found.", path);
        }
        return p_default;
    }

    if (node.type() != toml::node_type::array) {
        if (log_enabled) {
            utils::log_reader("Path '{}' was found, but it's not an array.", path);
        }
        return p_default;
    }
    
    Array array = {};
    for (auto&& node : *node.as_array()) {
        array.append(utils::to_variant(node));
    }

    return array;
}

// dictionary

// An empty path returns the root table.
Dictionary TomlReader::get_table(const String& p_path, const Dictionary& p_default) const {
    if (!has_doc) {
        return p_default;
    }

    const toml::table* table = find_table(utils::to_str(p_path));
    if (table == nullptr) {
        return p_default;
    }

    return utils::to_dictionary(*table);
}

// An empty path returns the keys of the root table.
TypedArray<String> TomlReader::get_table_keys(const String& p_path, const TypedArray<String>& p_default) const {
    if (!has_doc) {
        return p_default;
    }

    const toml::table* table = find_table(utils::to_str(p_path));
    if (table == nullptr) {
        return p_default;
    }

    TypedArray<String> keys = {};
    for (auto&& [key, value] : *table) {
        keys.append(utils::to_string(key.str()));
    }

    return keys;
}

// Instance

// Sets the script variables of an existing instance from the table at path.
// Variables missing from the table keep their current value. Returns false
// when the table cannot be found, or a value could not be read.
// An empty path reads from the root table.
bool TomlReader::fill_instance(const String& p_path, const Ref<TomlSerializable>& p_instance) const {
    if (!has_doc) {
        return false;
    }

    const std::string path = utils::to_str(p_path);
    if (p_instance.is_null()) {
        if (log_enabled) {
            utils::log_reader("No instance was given for '{}'.", utils::display_path(path));
        }
        return false;
    }

    const toml::table* table = find_table(path);
    if (table == nullptr) {
        return false;
    }

    return fill_from_table(*table, *p_instance.ptr(), path, log_enabled);
}

// Creates an instance of a script class, like Player, and fills it from the
// table at path. Returns null when the table cannot be found, or the class
// cannot be created. Values that could not be read keep their defaults.
// An empty path reads from the root table.
Ref<TomlSerializable> TomlReader::get_instance(const String& p_path, const Ref<Script>& p_script) const {
    if (!has_doc) {
        return {};
    }

    const std::string path = utils::to_str(p_path);
    if (p_script.is_null()) {
        if (log_enabled) {
            utils::log_reader("No class was given for '{}'.", utils::display_path(path));
        }
        return {};
    }

    const toml::table* table = find_table(path);
    if (table == nullptr) {
        return {};
    }

    Ref<TomlSerializable> instance = create_instance(p_script);
    if (instance.is_null()) {
        if (log_enabled) {
            utils::log_reader("Could not create an instance for '{}'. The class must extend TomlSerializable, and its _init() must not take arguments.", utils::display_path(path));
        }
        return {};
    }

    fill_from_table(*table, *instance.ptr(), path, log_enabled);
    return instance;
}
