#pragma once

#include "godot_cpp/classes/ref_counted.hpp"
#include "godot_cpp/classes/wrapped.hpp"
#include "godot_cpp/variant/array.hpp"
#include "godot_cpp/variant/dictionary.hpp"
#include "godot_cpp/variant/typed_array.hpp"
#include "godot_cpp/variant/variant.hpp"

#include <memory>
#include <cstdint>
#include <utility>

#include "fmt/format.h"

#include "toml++/toml.hpp"

#include "godot_cpp/classes/script.hpp"

#include "toml_serializable.h"
#include "utils.h"

using namespace godot;

class TomlReader : public RefCounted {
    GDCLASS(TomlReader, RefCounted)

private:
    toml::table doc;
    bool has_doc = false;

    bool log_enabled = false;

    template<typename T>
    T get_value(const std::string& path, const T& default_val) const {
        if (!has_doc) {
            return default_val;
        }

        toml::node_view<const toml::node> node = doc.at_path(path);

        if (!node) {
            if (log_enabled) {
                utils::log_reader("Path '{}' was not found", path);
            }
            return default_val;
        }

        std::optional<T> val = node.value_exact<T>();
        if (!val) {
            if (log_enabled) {
                utils::log_reader("Value at path '{}' is a {}, not a {}", path, utils::type_name(node.type()), utils::type_name(toml::impl::node_type_of<T>));
            }
            return default_val;
        }

        return *val;
    }

    // Finds the table at path. An empty path means the root table.
    // Returns nullptr, and logs why, when there is no table at path.
    const toml::table* find_table(const std::string& path) const {
        if (path.empty()) {
            return &doc;
        }

        toml::node_view<const toml::node> node = doc.at_path(path);
        if (!node) {
            if (log_enabled) {
                utils::log_reader("Path '{}' was not found.", path);
            }
            return nullptr;
        }

        const toml::table* table = node.as_table();
        if (table == nullptr) {
            if (log_enabled) {
                utils::log_reader("Path '{}' was found, but it's not a table.", path);
            }
            return nullptr;
        }

        return table;
    }

protected:
    static void _bind_methods();

public:
    ~TomlReader() override = default;

    bool try_parse(const String& p_content);
    void enable_log(bool val);

    bool exists(const String& p_path) const;

    String get_string(const String& p_path, const String& p_default = "") const;
    TypedArray<String> get_string_arr(const String& p_path, const TypedArray<String>& p_default = {}) const;

    int64_t get_int(const String& p_path, int64_t p_default = 0) const;
    TypedArray<int64_t> get_int_arr(const String& p_path, const TypedArray<int64_t>& p_default = {}) const;

    double get_float(const String& p_path, double p_default = 0.0) const;
    TypedArray<double> get_float_arr(const String& p_path, const TypedArray<double>& p_default = {}) const;

    bool get_bool(const String& p_path, bool p_default = false) const;
    TypedArray<bool> get_bool_arr(const String& p_path, const TypedArray<bool>& p_default = {}) const;

    Array get_array(const String& p_path, const Array& p_default = {}) const;

    Dictionary get_table(const String& p_path, const Dictionary& p_default = {}) const;
    TypedArray<String> get_table_keys(const String& p_path, const TypedArray<String>& p_default = {}) const;

    bool fill_instance(const String& p_path, const Ref<TomlSerializable>& p_instance) const;
    Ref<TomlSerializable> get_instance(const String& p_path, const Ref<Script>& p_script) const;
};
