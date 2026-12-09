#include "toml_reader.h"
#include "godot_cpp/variant/char_string.hpp"
#include "toml++/impl/forward_declarations.hpp"
#include "toml++/impl/node_view.hpp"
#include <cstdint>

#include "toml++/impl/parse_error.hpp"
#include "utils.h"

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
}

TomlReader::TomlReader() {
    log_enabled = false;
    has_doc = false;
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
            log("Could not parse content at line {}, column {}: {}", err.source().begin.line, err.source().begin.column, err.description());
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

    const std::string path = utils::to_str(p_path);
    if (doc.at_path(path).type() == toml::node_type::none) {
        if (log_enabled) {
            log("TOML document does not contain path '{}'.", path);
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
            log("Path '{}' was not found.", path);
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
            log("Path '{}' was not found.", path);
        }
        return p_default;
    }

    if (node.type() != toml::node_type::array) {
        if (log_enabled) {
            log("Path '{}' was found, but it's not an array.", path);
        }
        return p_default;
    }
    
    TypedArray<String> array = {};
    for (auto&& elm : *node.as_array()) {
        const toml::value<std::string>* s = elm.as_string();
        
        if (s == nullptr) {
            if (log_enabled) {
                log("Value at node is '{}'. Expected a string. Value is ignored.", utils::type_name(elm.type()));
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
            log("Path '{}' was not found.", path);
        }
        return p_default;
    }

    if (node.type() != toml::node_type::array) {
        if (log_enabled) {
            log("Path '{}' was found, but it's not an array.", path);
        }
        return p_default;
    }
    
    TypedArray<int64_t> array = {};
    for (auto&& elm : *node.as_array()) {
        const toml::value<int64_t>* i = elm.as_integer();

        if (i == nullptr) {
            if (log_enabled) {
                log("Value at node is '{}'. Expected an int. Value is ignored.", utils::type_name(elm.type()));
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
            log("Path '{}' was not found.", path);
        }
        return p_default;
    }

    if (node.type() != toml::node_type::array) {
        if (log_enabled) {
            log("Path '{}' was found, but it's not an array.", path);
        }
        return p_default;
    }
    
    TypedArray<double> array = {};
    for (auto&& elm : *node.as_array()) {
        const toml::value<double>* f = elm.as_floating_point();
        
        if (f == nullptr) {
            if (log_enabled) {
                log("Value at node is '{}'. Expected a float. Value is ignored.", utils::type_name(elm.type()));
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
            log("Path '{}' was not found.", path);
        }
        return p_default;
    }

    if (node.type() != toml::node_type::array) {
        if (log_enabled) {
            log("Path '{}' was found, but it's not an array.", path);
        }
        return p_default;
    }
    
    TypedArray<bool> array = {};
    for (auto&& elm : *node.as_array()) {
        const toml::value<bool>* b = elm.as_boolean();

        if (b == nullptr) {
            if (log_enabled) {
                log("Value at node is '{}'. Expected a bool. Value is ignored.", utils::type_name(elm.type()));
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
            log("Path '{}' was not found.", path);
        }
        return p_default;
    }

    if (node.type() != toml::node_type::array) {
        if (log_enabled) {
            log("Path '{}' was found, but it's not an array.", path);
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

Dictionary TomlReader::get_table(const String& p_path, const Dictionary& p_default) const {
    if (!has_doc) {
        return p_default;
    }

    const std::string path = utils::to_str(p_path);
    toml::node_view<const toml::node> node = doc.at_path(path);

    if (!node) {
        if (log_enabled) {
            log("Path '{}' was not found.", path);
        }
        return p_default;
    }

    if (node.type() != toml::node_type::table) {
        if (log_enabled) {
            log("Path '{}' was found, but it's not a table.", path);
        }
        return p_default;
    }

    return utils::to_dictionary(*node.as_table());
}

TypedArray<String> TomlReader::get_table_keys(const String& p_path, const TypedArray<String>& p_default) const {
    if (!has_doc) {
        return p_default;
    }

    const std::string path = utils::to_str(p_path);
    toml::node_view<const toml::node> node = doc.at_path(path);

    if (!node) {
        if (log_enabled) {
            log("Path '{}' was not found.", path);
        }
        return p_default;
    }

    if (node.type() != toml::node_type::table) {
        if (log_enabled) {
            log("Path '{}' was found, but it's not a table.", path);
        }
        return p_default;
    }

    TypedArray<String> keys = {};
    for (auto&& [key, value] : *node.as_table()) {
        keys.append(utils::to_string(key.str()));
    }

    return keys;
}
