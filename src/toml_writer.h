#pragma once

#include "godot_cpp/classes/ref_counted.hpp"
#include "godot_cpp/classes/wrapped.hpp"
#include "godot_cpp/variant/array.hpp"
#include "godot_cpp/variant/dictionary.hpp"
#include "godot_cpp/variant/variant.hpp"

#include "toml++/toml.hpp"

#include "toml_serializable.h"
#include "utils.h"

#include <memory>

using namespace godot;

class TomlWriter : public RefCounted {
    GDCLASS(TomlWriter, RefCounted)

private:
    toml::table tbl;
    bool log_enabled = false;

    // Stores a table at path. An empty path replaces the whole document.
    bool store_table(const std::string& path, toml::table&& table);

protected:
    static void _bind_methods();

public:
    ~TomlWriter() override = default;

    void enable_log(bool val);
    String serialize(bool prune);

    bool set_string(const String& p_path, const String& p_value);
    bool set_int(const String& p_path, int64_t p_value);
    bool set_float(const String& p_path, double p_value);
    bool set_bool(const String& p_path, bool p_value);

    bool set_array(const String& p_path, const Array& p_array);
    bool set_table(const String& p_path, const Dictionary& p_table);
    bool set_instance(const String& p_path, const Ref<TomlSerializable>& p_instance);
};
