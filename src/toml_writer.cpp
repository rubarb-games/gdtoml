#include "godot_cpp/core/class_db.hpp"
#include "godot_cpp/variant/utility_functions.hpp"

#include "fmt/printf.h"
#include "toml++/impl/forward_declarations.hpp"

#include <cstdint>

#include "toml_writer.h"
#include "utils.h"

void TomlWriter::_bind_methods() {
    godot::ClassDB::bind_method(D_METHOD("enable_log", "value"), &TomlWriter::enable_log);
    godot::ClassDB::bind_method(D_METHOD("serialize", "prune"), &TomlWriter::serialize, DEFVAL(true));
    
    godot::ClassDB::bind_method(D_METHOD("set_string", "path", "value"), &TomlWriter::set_string);
    godot::ClassDB::bind_method(D_METHOD("set_int", "path", "value"), &TomlWriter::set_int);
    godot::ClassDB::bind_method(D_METHOD("set_float", "path", "value"), &TomlWriter::set_float);
    godot::ClassDB::bind_method(D_METHOD("set_bool", "path", "value"), &TomlWriter::set_bool);
    
    godot::ClassDB::bind_method(D_METHOD("set_array", "path", "array"), &TomlWriter::set_array);
    godot::ClassDB::bind_method(D_METHOD("set_table", "path", "dictionary"), &TomlWriter::set_table);
}

TomlWriter::TomlWriter() {
    tbl = toml::table{};
    log_enabled = false;
}

void TomlWriter::enable_log(const bool val) {
    log_enabled = val;
    if (log_enabled) {
        log("Enable logging");
    } else {
        log("Disable logging");
    }
}

String TomlWriter::serialize(bool prune = true) {
    toml::table copy = tbl;

    if (prune) {
        copy.prune();
    }

    toml::format_flags flags = 
        toml::format_flags::allow_unicode_strings |
        toml::format_flags::allow_multi_line_strings;

    std::ostringstream stream;
    stream << toml::toml_formatter{ copy, flags };
    return utils::to_string(stream.str());
}

// Basic data types

bool TomlWriter::set_string(const String& p_path, const String& p_value) {
    return utils::inject_value(tbl, toml::path{ utils::to_str(p_path) }, utils::to_str(p_value));
}

bool TomlWriter::set_int(const String& p_path, const int64_t p_value) {
    return utils::inject_value(tbl, toml::path{ utils::to_str(p_path) }, static_cast<int64_t>(p_value));
}

bool TomlWriter::set_float(const String& p_path, const double p_value) {
    return utils::inject_value(tbl, toml::path{ utils::to_str(p_path) }, static_cast<double>(p_value));
}

bool TomlWriter::set_bool(const String& p_path, const bool p_value) {
    return utils::inject_value(tbl, toml::path{ utils::to_str(p_path) }, static_cast<bool>(p_value));
}

// Array

// Stores the array if at least some of its values could be serialized.
// Skipped values are logged by array_to_toml.
bool TomlWriter::set_array(const String& p_path, const Array& p_array) {
    const std::string path = utils::to_str(p_path);

    toml::array array;
    if (utils::array_to_toml(p_array, array, path, log_enabled) == utils::SerializeResult::NONE_SERIALIZED) {
        if (log_enabled) {
            log("None of the values for '{}' could be serialized. Nothing was stored.", path);
        }
        return false;
    }

    return utils::inject_value(tbl, toml::path{ path }, std::move(array));
}

// Table

// Stores the table if at least some of its values could be serialized.
// Skipped keys and values are logged by dictionary_to_toml.
bool TomlWriter::set_table(const String& p_path, const Dictionary& p_dictionary) {
    const std::string path = utils::to_str(p_path);

    toml::table table;
    if (utils::dictionary_to_toml(p_dictionary, table, path, log_enabled) == utils::SerializeResult::NONE_SERIALIZED) {
        if (log_enabled) {
            log("None of the values for '{}' could be serialized. Nothing was stored.", path);
        }
        return false;
    }

    return utils::inject_value(tbl, toml::path{ path }, std::move(table));
}
