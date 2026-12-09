#pragma once

#include "godot_cpp/variant/array.hpp"
#include "godot_cpp/variant/string.hpp"
#include "godot_cpp/variant/dictionary.hpp"
#include "godot_cpp/variant/variant.hpp"

#include "fmt/printf.h"
#include "toml++/toml.hpp"

#include <cstdint>
#include <string_view>
#include <memory>
#include <optional>
#include <functional>

using namespace godot;

namespace utils {

// forward declarations
inline bool append_variant(toml::array& output, const Variant& value);
inline bool insert_variant(toml::table& output, const std::string& key, const Variant& value);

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

// Creates a set of nested tables, starting at the provided root node.
inline toml::table* create_path(
    toml::table& root, 
    const toml::path& path
    ) {
    
    if (path.empty()) {
        return nullptr;
    }

    toml::table* current = &root;

    // Traverse all components except the leaf.
    for (size_t i = 0; i < path.size() - 1; ++i) {
        const auto& component = path[i];

        // A toml::path supports array indices, like [2] to get a specific
        // element from an array. Can't see a reason for supporting array
        // indices when creating a node hierarchy. This is for creating
        // a set of nested tables.
        if (component.type() != toml::path_component_type::key) {
            return nullptr;
        }

        const auto& key = component.key();
        auto it = current->find(key);

        // node->end() is an iterator pointing to the position after
        // the last key-value pair of the table.
        // When find() could not find a key, it will point to the position 
        // after the last key-value pair. 
        if (it == current->end()) {
            auto result = current->insert(key, toml::table{});
            // result.first is an iterator. It points to the position
            // where the newly created table was inserted
            it = result.first;
        }

        // at this point, it points to the key-value pair either
        // found by find() or created by insert(). it->first is the
        // key, and it->second is the value.
        current = it->second.as_table();

        if (!current) {
            // std::cerr << "Path component is not a table: "
            //           << key << '\n';
            return nullptr;
        }
    }

    return current;
}

// TODO: return an error code, to enable more informative logging on the calling side
template <typename T>
inline bool inject_value(toml::table& doc, const toml::path& path, T value) {
    if (path.empty()) {
        return false;
    }

    // utils::create_path can only create the path up to, but not
    // including, the leaf node. The leaf node might be an array 
    // index, which is not supported in this case.
    const auto& leaf = path[path.size() - 1];
    if (leaf.type() != toml::path_component_type::key) {
        return false;
    }

    // parent is an std::optional
    toml::table* parent = utils::create_path(doc, path);
    if (parent == nullptr) {
        return false;
    }

    // auto& table = parent->get();
    const auto& key = leaf.key();

    // insert() inserts only if the key is not already present.
    // .second returns true when insert succeeded
    return parent->insert_or_assign(key, std::move(value)).second;
}

inline bool array_to_toml(const Array& array, toml::array& toml_array) {
    for (int64_t i = 0; i < array.size(); ++i) {
        // Halt on values that cannot be turned into toml nodes.
        // gdtoml will not make assumptions about your data types.
        if (!append_variant(toml_array, array[i])) {
            // UtilityFunctions::print(to_string(fmt::sprintf("cannot append variant at index {}", i)));
            // print error
            return false;
        }
    }

    return true;
}

inline bool dictionary_to_toml(const Dictionary& dictionary, toml::table& toml_table) {
    Array keys = dictionary.keys();
    
    for (int64_t i = 0; i < keys.size(); ++i) {
        Variant key = keys[i];
        Variant value = dictionary[key];
        Variant::Type key_type = key.get_type();
        
        if (key_type != Variant::STRING 
            && key_type != Variant::STRING_NAME 
            && key_type != Variant::INT
            && key_type != Variant::FLOAT) {
            continue;
        }

        std::string key_str = to_str(key);
        switch (value.get_type()) {
            case Variant::BOOL:
                toml_table.insert_or_assign(key_str, static_cast<bool>(value));
                break;

            case Variant::INT:
                toml_table.insert_or_assign(key_str, static_cast<int64_t>(value));
                break;

            case Variant::FLOAT:
                toml_table.insert_or_assign(key_str, static_cast<double>(value));
                break;

            case Variant::STRING:
            case Variant::STRING_NAME: {
                toml_table.insert_or_assign(key_str, to_str(value));
                break;
            }

            case Variant::DICTIONARY: {
                toml::table nested;
                if (dictionary_to_toml(value, nested)) {
                    toml_table.insert_or_assign(key_str, std::move(nested));
                }
                break;
            }

            case Variant::ARRAY: {
                toml::array nested;
                if (array_to_toml(value, nested)) {
                    toml_table.insert_or_assign(key_str, std::move(nested));
                }
                break;
            }

            default:
                continue;
        }
    }

    return true;
}

inline bool append_variant(toml::array& output, const Variant& value) {
    switch (value.get_type()) {
        case Variant::BOOL:
            output.push_back(static_cast<bool>(value));
            return true;

        case Variant::INT:
            output.push_back(static_cast<int64_t>(value));
            return true;

        case Variant::FLOAT:
            output.push_back(static_cast<double>(value));
            return true;

        case Variant::STRING:
        case Variant::STRING_NAME:
        {
            output.push_back(to_str(value));
            return true;
        }

        case Variant::DICTIONARY:
        {
            toml::table nested;

            if (!dictionary_to_toml(value, nested))
                return false;

            output.push_back(std::move(nested));
            return true;
        }

        case Variant::ARRAY:
        {
            Array nested_array = value;
            toml::array nested;

            for (int64_t i = 0; i < nested_array.size(); ++i)
            {
                if (!append_variant(nested, nested_array[i]))
                    return false;
            }

            output.push_back(std::move(nested));
            return true;
        }

        default:
            return false;
    }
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
        case toml::node_type::string:           { return utils::to_string(*node.value<std::string>()); }
        case toml::node_type::integer:          { return node.value<int64_t>().value(); }
        case toml::node_type::floating_point:   { return node.value<double>().value(); }
        case toml::node_type::boolean:          { return node.value<bool>().value(); }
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

}