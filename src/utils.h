#pragma once

#include "godot_cpp/variant/array.hpp"
#include "godot_cpp/variant/string.hpp"
#include "godot_cpp/variant/dictionary.hpp"
#include "godot_cpp/variant/variant.hpp"
#include "godot_cpp/variant/typed_array.hpp"
#include "godot_cpp/variant/utility_functions.hpp"
#include "godot_cpp/classes/global_constants.hpp"
#include "godot_cpp/classes/script.hpp"

#include "toml_serializable.h"

#include "fmt/format.h"
#include "toml++/toml.hpp"

#include <cstdint>
#include <utility>
#include <string_view>
#include <memory>
#include <optional>
#include <functional>

using namespace godot;

namespace utils {

// Result of converting a Godot Array or Dictionary to TOML.
// An enum class, because godot-cpp already has a global OK.
enum class SerializeResult {
    OK,              // Every value was serialized. Also used for an empty input.
    VALUES_SKIPPED,  // Some values could not be serialized and were left out.
    NONE_SERIALIZED, // The input had values, but none of them could be serialized.
};

// forward declarations
inline SerializeResult array_to_toml(const Array& array, toml::array& output, const std::string& path, bool log_enabled);
inline SerializeResult dictionary_to_toml(const Dictionary& dictionary, toml::table& output, const std::string& path, bool log_enabled);
inline SerializeResult instance_to_toml(TomlSerializable& instance, toml::table& output, const std::string& path, bool log_enabled);

inline std::string to_str(const String& p_string) {
    auto utf8 = p_string.utf8();
    return std::string(utf8.get_data(), utf8.length());
}

inline String to_string(const std::string& p_string) {
    return String::utf8(p_string.data(), p_string.length());
}

inline String to_string(const std::optional<std::string_view>& p_optional) {
    if (!p_optional) {
        return {};
    }
    std::string_view view = p_optional.value();
    return String::utf8(view.data(), view.length());
}

inline String to_string(const std::string_view& p_string_view) {
    return String::utf8(p_string_view.data(), p_string_view.length());
}

// Prints a log message from the writer. Takes a format string and the values
// for it, like fmt::format: log_writer("Skipped '{}'", path)
template<typename... Args>
inline void log_writer(fmt::format_string<Args...> format, Args&&... args) {
    std::string message = "[gdtoml.toml_writer] " + fmt::format(format, std::forward<Args>(args)...);
    UtilityFunctions::print(to_string(message));
}

// Prints a log message from the reader. Takes a format string and the values
// for it, like fmt::format: log_reader("Skipped '{}'", path)
template<typename... Args>
inline void log_reader(fmt::format_string<Args...> format, Args&&... args) {
    std::string message = "[gdtoml.toml_reader] " + fmt::format(format, std::forward<Args>(args)...);
    UtilityFunctions::print(to_string(message));
}

inline std::string type_name(toml::node_type type) {
    switch (type) {
        case toml::node_type::table:          return "table";
        case toml::node_type::array:          return "array";
        case toml::node_type::string:         return "string";
        case toml::node_type::integer:        return "int";
        case toml::node_type::floating_point: return "float";
        case toml::node_type::boolean:        return "bool";
        case toml::node_type::date:           return "date";
        case toml::node_type::time:           return "time";
        case toml::node_type::date_time:      return "date-time";
        default:                              return "none";
    }
}

// Stores value at path, creating any missing tables along the way.
// An existing value at path is replaced. Returns false, and logs why, when
// nothing could be stored.
template <typename T>
inline bool inject_value(toml::table& doc, const std::string& path_str, T value, bool log_enabled) {
    // toml::path is empty when path_str is not a valid path.
    toml::path path{ path_str };
    if (path.empty()) {
        if (log_enabled) {
            log_writer("'{}' is not a valid path. Nothing was stored.", path_str);
        }
        return false;
    }

    // The whole path is checked before anything is created, so a failed
    // call does not leave empty tables behind.
    for (size_t i = 0; i < path.size(); ++i) {
        // toml++ reads "" and "a..b" as paths with empty keys. That is valid
        // TOML, but from GDScript it is almost certainly a mistake.
        if (path[i].type() == toml::path_component_type::key && path[i].key().empty()) {
            if (log_enabled) {
                log_writer("Path '{}' is empty or has an empty part. Nothing was stored.", path_str);
            }
            return false;
        }

        // Array indices, like [2], are not supported.
        if (path[i].type() != toml::path_component_type::key) {
            if (log_enabled) {
                log_writer("Path '{}' contains an array index. Array indices are not supported when setting values. Nothing was stored.", path_str);
            }
            return false;
        }
    }

    // Walk every component except the last one, creating missing tables.
    toml::table* parent = &doc;
    for (size_t i = 0; i < path.size() - 1; ++i) {
        const std::string& key = path[i].key();
        toml::node* node = parent->get(key);

        if (node == nullptr) {
            // insert() returns a pair. .first points to the new key-value pair.
            parent = parent->insert(key, toml::table{}).first->second.as_table();
            continue;
        }

        parent = node->as_table();
        if (parent == nullptr) {
            if (log_enabled) {
                log_writer("Cannot store '{}': '{}' holds a value of type {}, not a table. Nothing was stored.", path_str, key, type_name(node->type()));
            }
            return false;
        }
    }

    const std::string& key = path[path.size() - 1].key();

    // Replacing a value with one of another type is allowed, but it may be a
    // mistake, for example when a whole table is replaced by a single value.
    const toml::node* existing = parent->get(key);
    if (existing != nullptr && existing->type() != toml::impl::node_type_of<T> && log_enabled) {
        log_writer("Replaced a value of type {} at '{}' with a value of type {}.", type_name(existing->type()), path_str, type_name(toml::impl::node_type_of<T>));
    }

    parent->insert_or_assign(key, std::move(value));
    return true;
}

// An empty path means the root table. Used to build paths for log messages.
inline std::string join_path(const std::string& path, const std::string& key) {
    if (path.empty()) {
        return key;
    }
    return path + "." + key;
}

// Shows an empty path as "(root)" in log messages.
inline std::string_view display_path(const std::string& path) {
    if (path.empty()) {
        return "(root)";
    }
    return path;
}

// Converts a packed array of ints, floats or strings to a TOML array.
// Only called for the packed types listed in array_to_toml and
// dictionary_to_toml. Other packed arrays, like PackedVector2Array, are not
// supported, just like Vector2 is not. PackedByteArray is not supported
// either: it usually holds binary data, which is better stored as base64.
inline void packed_array_to_toml(const Variant& value, toml::array& output) {
    switch (value.get_type()) {
        case Variant::PACKED_INT32_ARRAY: {
            PackedInt32Array packed = value;
            for (int64_t i = 0; i < packed.size(); ++i) {
                output.push_back(static_cast<int64_t>(packed[i]));
            }
            break;
        }

        case Variant::PACKED_INT64_ARRAY: {
            PackedInt64Array packed = value;
            for (int64_t i = 0; i < packed.size(); ++i) {
                output.push_back(packed[i]);
            }
            break;
        }

        case Variant::PACKED_FLOAT32_ARRAY: {
            PackedFloat32Array packed = value;
            for (int64_t i = 0; i < packed.size(); ++i) {
                output.push_back(static_cast<double>(packed[i]));
            }
            break;
        }

        case Variant::PACKED_FLOAT64_ARRAY: {
            PackedFloat64Array packed = value;
            for (int64_t i = 0; i < packed.size(); ++i) {
                output.push_back(packed[i]);
            }
            break;
        }

        case Variant::PACKED_STRING_ARRAY: {
            PackedStringArray packed = value;
            for (int64_t i = 0; i < packed.size(); ++i) {
                output.push_back(to_str(packed[i]));
            }
            break;
        }

        default:
            break;
    }
}

// The type of a value, for log messages. For objects, this is the class_name
// of the script, like "Player", or the Godot class, like "Node".
inline std::string describe_type(const Variant& value) {
    if (value.get_type() == Variant::OBJECT) {
        Object* object = value;
        if (object != nullptr) {
            Ref<Script> script = object->get_script();
            if (script.is_valid() && !script->get_global_name().is_empty()) {
                return to_str(script->get_global_name());
            }
            return to_str(object->get_class());
        }
    }
    return to_str(Variant::get_type_name(value.get_type()));
}

// Whether values of a Godot type can be written to TOML. NIL means any type,
// as in an untyped array. OBJECT is accepted here, because objects are
// checked one by one: TomlSerializable objects are written, others skipped.
inline bool is_storable_type(int64_t type) {
    switch (type) {
        case Variant::NIL:
        case Variant::BOOL:
        case Variant::INT:
        case Variant::FLOAT:
        case Variant::STRING:
        case Variant::STRING_NAME:
        case Variant::ARRAY:
        case Variant::DICTIONARY:
        case Variant::OBJECT:
        case Variant::PACKED_INT32_ARRAY:
        case Variant::PACKED_INT64_ARRAY:
        case Variant::PACKED_FLOAT32_ARRAY:
        case Variant::PACKED_FLOAT64_ARRAY:
        case Variant::PACKED_STRING_ARRAY:
            return true;
        default:
            return false;
    }
}

inline bool is_supported_key(Variant::Type type) {
    return type == Variant::STRING
        || type == Variant::STRING_NAME
        || type == Variant::INT
        || type == Variant::FLOAT;
}

// Whether a property value of a TomlSerializable can be written without the
// _to_toml hook. A typed array or dictionary, like Array[Vector2], counts as
// unsupported when its type is, so the hook can convert the whole value.
inline bool is_storable(const Variant& value) {
    switch (value.get_type()) {
        case Variant::OBJECT:
            return Object::cast_to<TomlSerializable>(value) != nullptr;

        case Variant::ARRAY: {
            Array array = value;
            return is_storable_type(array.get_typed_builtin());
        }

        case Variant::DICTIONARY: {
            Dictionary dictionary = value;
            Variant::Type key_type = static_cast<Variant::Type>(dictionary.get_typed_key_builtin());
            return (key_type == Variant::NIL || is_supported_key(key_type))
                && is_storable_type(dictionary.get_typed_value_builtin());
        }

        default:
            return value.get_type() != Variant::NIL && is_storable_type(value.get_type());
    }
}

// Whether an entry from get_property_list() is a script variable (var or
// @export var), as opposed to a built-in property of the object.
inline bool is_script_variable(const Dictionary& property) {
    int64_t usage = property["usage"];
    return (usage & PROPERTY_USAGE_SCRIPT_VARIABLE) != 0;
}

// Whether an Array or Dictionary holds a value that array_to_toml or
// dictionary_to_toml will leave out. Nested TomlSerializable objects count as
// supported, because they handle their own values. Only used for logging.
inline bool has_unsupported_values(const Variant& value) {
    switch (value.get_type()) {
        case Variant::ARRAY: {
            Array array = value;
            for (int64_t i = 0; i < array.size(); ++i) {
                if (has_unsupported_values(array[i])) {
                    return true;
                }
            }
            return false;
        }

        case Variant::DICTIONARY: {
            Dictionary dictionary = value;
            Array keys = dictionary.keys();
            for (int64_t i = 0; i < keys.size(); ++i) {
                const Variant& key = keys[i];
                if (!is_supported_key(key.get_type()) || has_unsupported_values(dictionary[key])) {
                    return true;
                }
            }
            return false;
        }

        case Variant::OBJECT:
            return Object::cast_to<TomlSerializable>(value) == nullptr;

        case Variant::NIL:
            return true;

        default:
            return !is_storable_type(value.get_type());
    }
}

// Works out the result from the number of values, the number of values
// that were left out, and whether a nested array or table left out values.
inline SerializeResult make_result(int64_t total, int64_t skipped, bool nested_skipped) {
    if (skipped == 0 && !nested_skipped) {
        return SerializeResult::OK;
    }
    if (skipped == total) {
        return SerializeResult::NONE_SERIALIZED;
    }
    return SerializeResult::VALUES_SKIPPED;
}

// Converts a Godot Array to a TOML array. Values that cannot be stored in
// TOML are left out. path is only used for logging.
// A nested array or table is always stored, even when some or all of its
// values were left out. serialize() prunes it if it ends up empty.
inline SerializeResult array_to_toml(const Array& array, toml::array& output, const std::string& path, bool log_enabled) {
    int64_t skipped = 0;
    bool nested_skipped = false;

    for (int64_t i = 0; i < array.size(); ++i) {
        const Variant& value = array[i];

        switch (value.get_type()) {
            case Variant::BOOL:
                output.push_back(static_cast<bool>(value));
                break;

            case Variant::INT:
                output.push_back(static_cast<int64_t>(value));
                break;

            case Variant::FLOAT:
                output.push_back(static_cast<double>(value));
                break;

            case Variant::STRING:
            case Variant::STRING_NAME:
                output.push_back(to_str(value));
                break;

            case Variant::DICTIONARY: {
                toml::table nested;
                if (dictionary_to_toml(value, nested, fmt::format("{}[{}]", path, i), log_enabled) != SerializeResult::OK) {
                    nested_skipped = true;
                }
                output.push_back(std::move(nested));
                break;
            }

            case Variant::ARRAY: {
                toml::array nested;
                if (array_to_toml(value, nested, fmt::format("{}[{}]", path, i), log_enabled) != SerializeResult::OK) {
                    nested_skipped = true;
                }
                output.push_back(std::move(nested));
                break;
            }

            case Variant::PACKED_INT32_ARRAY:
            case Variant::PACKED_INT64_ARRAY:
            case Variant::PACKED_FLOAT32_ARRAY:
            case Variant::PACKED_FLOAT64_ARRAY:
            case Variant::PACKED_STRING_ARRAY: {
                toml::array packed;
                packed_array_to_toml(value, packed);
                output.push_back(std::move(packed));
                break;
            }

            case Variant::OBJECT: {
                TomlSerializable* instance = Object::cast_to<TomlSerializable>(value);
                if (instance != nullptr && !instance->is_being_written) {
                    toml::table nested;
                    if (instance_to_toml(*instance, nested, fmt::format("{}[{}]", path, i), log_enabled) != SerializeResult::OK) {
                        nested_skipped = true;
                    }
                    output.push_back(std::move(nested));
                    break;
                }

                skipped++;
                if (log_enabled && instance != nullptr) {
                    log_writer("Skipped '{}[{}]': {} refers back to an object that is already being written.", path, i, describe_type(value));
                } else if (log_enabled) {
                    log_writer("Skipped '{}[{}]': {} cannot be stored in TOML.", path, i, describe_type(value));
                }
                break;
            }

            default:
                skipped++;
                if (log_enabled) {
                    log_writer("Skipped '{}[{}]': {} cannot be stored in TOML.", path, i, describe_type(value));
                }
                break;
        }
    }

    return make_result(array.size(), skipped, nested_skipped);
}

// Converts a Godot Dictionary to a TOML table. Keys and values that cannot be
// stored in TOML are left out. path is only used for logging.
// Nested arrays and tables are handled like in array_to_toml.
inline SerializeResult dictionary_to_toml(const Dictionary& dictionary, toml::table& output, const std::string& path, bool log_enabled) {
    Array keys = dictionary.keys();
    int64_t skipped = 0;
    bool nested_skipped = false;

    for (int64_t i = 0; i < keys.size(); ++i) {
        const Variant& key = keys[i];

        if (!is_supported_key(key.get_type())) {
            skipped++;
            if (log_enabled) {
                log_writer("Skipped key '{}' in '{}': {} cannot be used as a TOML key.", to_str(key), display_path(path), to_str(Variant::get_type_name(key.get_type())));
            }
            continue;
        }

        std::string key_str = to_str(key);
        const Variant& value = dictionary[key];

        // Different Godot keys can become the same TOML key, like 1 and "1".
        if (log_enabled && output.contains(key_str)) {
            log_writer("More than one key in '{}' becomes '{}' in TOML. Only the last one is kept.", display_path(path), key_str);
        }

        switch (value.get_type()) {
            case Variant::BOOL:
                output.insert_or_assign(key_str, static_cast<bool>(value));
                break;

            case Variant::INT:
                output.insert_or_assign(key_str, static_cast<int64_t>(value));
                break;

            case Variant::FLOAT:
                output.insert_or_assign(key_str, static_cast<double>(value));
                break;

            case Variant::STRING:
            case Variant::STRING_NAME:
                output.insert_or_assign(key_str, to_str(value));
                break;

            case Variant::DICTIONARY: {
                toml::table nested;
                if (dictionary_to_toml(value, nested, join_path(path, key_str), log_enabled) != SerializeResult::OK) {
                    nested_skipped = true;
                }
                output.insert_or_assign(key_str, std::move(nested));
                break;
            }

            case Variant::ARRAY: {
                toml::array nested;
                if (array_to_toml(value, nested, join_path(path, key_str), log_enabled) != SerializeResult::OK) {
                    nested_skipped = true;
                }
                output.insert_or_assign(key_str, std::move(nested));
                break;
            }

            case Variant::PACKED_INT32_ARRAY:
            case Variant::PACKED_INT64_ARRAY:
            case Variant::PACKED_FLOAT32_ARRAY:
            case Variant::PACKED_FLOAT64_ARRAY:
            case Variant::PACKED_STRING_ARRAY: {
                toml::array packed;
                packed_array_to_toml(value, packed);
                output.insert_or_assign(key_str, std::move(packed));
                break;
            }

            case Variant::OBJECT: {
                TomlSerializable* instance = Object::cast_to<TomlSerializable>(value);
                if (instance != nullptr && !instance->is_being_written) {
                    toml::table nested;
                    if (instance_to_toml(*instance, nested, join_path(path, key_str), log_enabled) != SerializeResult::OK) {
                        nested_skipped = true;
                    }
                    output.insert_or_assign(key_str, std::move(nested));
                    break;
                }

                skipped++;
                if (log_enabled && instance != nullptr) {
                    log_writer("Skipped '{}': {} refers back to an object that is already being written.", join_path(path, key_str), describe_type(value));
                } else if (log_enabled) {
                    log_writer("Skipped '{}': {} cannot be stored in TOML.", join_path(path, key_str), describe_type(value));
                }
                break;
            }

            default:
                skipped++;
                if (log_enabled) {
                    log_writer("Skipped '{}': {} cannot be stored in TOML.", join_path(path, key_str), describe_type(value));
                }
                break;
        }
    }

    return make_result(keys.size(), skipped, nested_skipped);
}

// Converts the script variables of a TomlSerializable to a TOML table.
// - Variables named by _toml_exclude_props() are left out.
// - Variables that are null are left out, because TOML has no null.
// - Values TOML cannot store are passed to the _to_toml() hook. When the
//   hook is missing or returns null, the variable is left out and logged.
// Nested TomlSerializable objects are converted the same way.
inline SerializeResult instance_to_toml(TomlSerializable& instance, toml::table& output, const std::string& path, bool log_enabled) {
    PackedStringArray excluded = instance.get_excluded_props();
    TypedArray<Dictionary> properties = instance.get_property_list();
    Dictionary values;
    int64_t skipped = 0;

    for (int64_t i = 0; i < properties.size(); ++i) {
        Dictionary property = properties[i];
        if (!is_script_variable(property)) {
            continue;
        }

        String name = property["name"];
        if (excluded.has(name)) {
            continue;
        }

        Variant value = instance.get(name);
        if (value.get_type() == Variant::NIL) {
            continue;
        }

        if (!is_storable(value)) {
            Variant converted = instance.call_to_toml(name, value);
            if (converted.get_type() == Variant::NIL || !is_storable(converted)) {
                skipped++;
                if (log_enabled) {
                    log_writer("Skipped '{}': {} cannot be stored in TOML. Convert it in {}._to_toml().", join_path(path, to_str(name)), describe_type(value), to_str(instance.get_type_name()));
                }
                continue;
            }
            value = converted;
        }

        // The hook only gets the class's own variables, not the values
        // inside them. Explain that once for the whole variable.
        if (log_enabled && has_unsupported_values(value)) {
            log_writer("'{}' holds values that cannot be stored in TOML, and they are left out. {}._to_toml() is only called for the class's own variables, not for values inside Arrays and Dictionaries. Use a class that extends TomlSerializable instead of a Dictionary.", join_path(path, to_str(name)), to_str(instance.get_type_name()));
        }

        values[name] = value;
    }

    // Marks the instance while its values are written, so a nested object
    // that refers back to it is skipped instead of being written forever.
    instance.is_being_written = true;
    SerializeResult result = dictionary_to_toml(values, output, path, log_enabled);
    instance.is_being_written = false;

    if (skipped == 0) {
        return result;
    }
    if (values.is_empty() || result == SerializeResult::NONE_SERIALIZED) {
        return SerializeResult::NONE_SERIALIZED;
    }
    return SerializeResult::VALUES_SKIPPED;
}

// Forward declarations
inline Variant to_variant(const toml::node& node);

inline Array to_array(const toml::array& toml_array) {
    Array result = {};

    for (auto&& element : toml_array) {
        result.append(to_variant(element));
    }

    return result;
}

inline Dictionary to_dictionary(const toml::table& table) {
    Dictionary dict;

    for (auto&& [key, value] : table) {
        dict[utils::to_string(key.str())] = to_variant(value);
    }

    return dict;
}

inline Variant to_variant(const toml::node& node) {
    switch (node.type()) {
        case toml::node_type::table:            { return to_dictionary(*node.as_table()); }
        case toml::node_type::array:            { return to_array(*node.as_array()); }
        case toml::node_type::string:           { return utils::to_string(node.as_string()->get()); }
        case toml::node_type::integer:          { return node.as_integer()->get(); }
        case toml::node_type::floating_point:   { return node.as_floating_point()->get(); }
        case toml::node_type::boolean:          { return node.as_boolean()->get(); }
        case toml::node_type::date: {
            std::ostringstream stream;
            stream << node.value<toml::date>().value();
            return utils::to_string(stream.str());
        }
        case toml::node_type::time: {
            std::ostringstream stream;
            stream << node.value<toml::time>().value();
            return utils::to_string(stream.str());
        }
        case toml::node_type::date_time: {
            std::ostringstream stream;
            stream << node.value<toml::date_time>().value();
            return utils::to_string(stream.str());
        }
        default: {
            return {};
        }
    }
}

}