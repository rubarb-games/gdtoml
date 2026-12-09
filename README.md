# gdtoml

A Godot addon for reading and writing TOML files. Uses the [TOML++](https://marzer.github.io/tomlplusplus/) library for all interactions with the TOML document.

Supports TOML 1.1. Built for Godot 4.5 and later.

Currently supported platforms:

- Linux
- Windows
- macOS

# Examples

```toml
[settings]
fullscreen = true
volume_master = 100

```

## Reading from a TOML file

```gdscript
var reader: TomlReader = TomlReader.new()
if Toml.parse_file(reader, ["res://sample.toml"]) != OK:
    printerr("Cannot parse TOML file.")
    return

var settings: Dictionary = reader.get_table("settings")
print(settings)

var fullscreen: bool = reader.get_bool("settings.fullscreen")
print("Fullscreen: %s" % fullscreen)
```

Prints:
```
{ "fullscreen": true, "volume_master": 100 }
Fullscreen: true
```

## Writing to a TOML file

```gdscript
var writer: TomlWriter = TomlWriter.new()
writer.set_table("settings", {
    "fullscreen": true,
    "volume_master": 100,
    })

writer.set_bool("settings.vsync", true)

# Serialize to text
var toml_str: String = writer.serialize()
print(toml_str)
```

Prints:
```toml
[settings]
fullscreen = true
volume_master = 100
vsync = true
```

# Install

- Download the zip file from the releases. Extract to your project's 'addon' folder, so that gdtoml is in 'addons/gdtoml'.
- Open the Godot editor, open project settings, and enable the plugin.

# Documentation

## Project settings

In the project settings, you will find a section called "gdtoml". There is only one option at the moment.

- **logging**: Turn on to enable logging. The setting itself doesn't actually do anything. You have to pass the setting value to TomlReader and TomlWriter. When the setting is located in project settings, it becomes easier to globally turn logging on or off, regardless of where in the code any of the TomlReader or TomlWriter classes are used. In a CI/CD system, you can this way easily toggle logging for different builds. This is how you use it:

```gdscript
var reader: TomlReader = TomlReader.new()
reader.enable_log(Toml.enable_logging())
```

## Logging

Logging only reports problems: errors, warnings and values that were skipped. Nothing is printed when everything works. Messages start with `[gdtoml.toml_reader]` or `[gdtoml.toml_writer]`, and always include the path the message is about. For example:

```
[gdtoml.toml_reader] Could not parse content at line 3, column 7: ...
[gdtoml.toml_writer] Skipped 'player.position': Vector2 cannot be stored in TOML.
[gdtoml.toml_writer] Cannot store 'settings.width.px': 'width' holds a value of type int, not a table. Nothing was stored.
```

## Paths

The path you pass to any of the `get_` or `set_` functions on TomlReader and TomlWriter supports dot notation and array accessors.

```toml
version = "1.0"

[settings]
fullscreen = true
vsync = true
options = ["left", "right", "down"] # sorry, I couldn't think of any better example

[settings.audio]
volume_master = 100
volume_sfx = 50
```

The version string is at the top level, so it can be fetched by calling `get_string("version")`. The fullscreen boolean belongs to a section called 'settings', and has to be fetched by `get_bool("settings.fullscreen")`. The volume settings are one level deeper, and can be fetched by calling `get_int("settings.audio.volume_master")`.

To get the options list, you can use `get_string_arr("settings.options")`, which will return an array of type `Array[String]`. Or you can fetch one of the values directly by using `get_string("settings.options[1]")` to get the `right` value.

### The empty path

An empty path, `""`, means the root table: the whole document.

- `reader.get_table("")` returns the whole document as a Dictionary.
- `reader.get_table_keys("")` returns the top-level keys.
- `reader.exists("")` returns true once a document has been parsed.
- `writer.set_table("", {...})` replaces the whole document.

The root is always a table, so the other functions treat an empty path as "not found" (reader) or as an invalid path (writer).

### Limitations

- **Array accessors only work when reading.** The `set_` functions on TomlWriter do not accept paths with array accessors, such as `settings.options[1]`. Use `set_array` to write the whole array instead.
- **Keys containing a dot cannot be reached with a path.** TOML allows quoted keys like `"dotted.key" = 1`, but a path always splits at the dot. Such keys are still included in `get_table` and `get_table_keys`.
- **Spaces are part of the key.** `"a . b"` is read as the keys `"a "` and `" b"`, so don't put spaces around the dots.

## Value types

TomlReader is strict about types. An int is only read as an int, and a float is only read as a float:

| TOML value | `get_int` | `get_float` | `get_bool` |
|---|---|---|---|
| `x = 25` | 25 | default | default |
| `x = 25.0` | default | 25.0 | default |
| `x = true` | default | default | true |

So if a float setting should be `5`, write `5.0` in the TOML file.

Dates and times are returned as strings by `get_array` and `get_table`, for example `"1979-05-27"` or `"1979-05-27T07:32:00Z"`. `get_string` does not return them, because they are not TOML strings.

## Get Array functions

TomlReader has several functions for getting arrays of specific types. When you use any of the functions that are specific to a type, such as `get_string_arr`, only values of that type will be returned, even if the array contains mixed values. The same strict rules apply as for single values: `get_float_arr` does not return ints.

```toml
mixed_list = ["left", "right", 999, "down"]
```

```gdscript
print(reader.get_string_arr("mixed_list"))
```

Will print: `["left", "right", "down"]`

## TomlReader API

All `get_` functions return the default value when no document has been parsed, when the path cannot be found, or when the value at the path has a different type. An empty string, `false`, an empty array or an empty table found in the document is returned as it is, not replaced by the default.

### Constructor

The constructor has no parameters. It creates an instance of the TomlReader. TomlReader inherits from RefCounted, so Godot will manage the memory for you.

```gdscript
var reader: TomlReader = TomlReader.new()
```

### enable_log(enable: bool)

Set to true to turn on logging for this instance of TomlReader. See the section about logging. Use the "gdtoml/logging" project setting to turn on and off logging globally. The Toml autoload has a function for getting the settings value. Use it like this:

```gdscript
var reader: TomlReader = TomlReader.new()
reader.enable_log(Toml.enable_logging())
```

### try_parse(content: String) -> bool

Pass a string of the TOML file that you want to parse. If it succeeds, the function will return true. Parsing a new string replaces the previous document. If parsing fails, the previous document is discarded too, and all `get_` functions return their default values until a parse succeeds.

The Toml autoload has a function for loading a file and passing the contents to the TomlReader. Use it like this:

```gdscript
var reader: TomlReader = TomlReader.new()
if Toml.parse_file(reader, ["res://sample.toml"]) != OK:
    printerr("Could not load the toml file.")
    return
```

The `Toml.parse_file()` function accepts an array of file paths. It will iterate through the array, and return the first file that successfully loads and parses. This is useful when a file can be in several places, and you want to prioritize one over the other.

### exists(path: String) -> bool

Returns true when the Toml document has a node at the given path, and false when it doesn't. Array accessors are supported, so `exists("settings.options[5]")` is false when the array has fewer than six values. An empty path returns true once a document has been parsed.

### get_string(path: String, default: String = "") -> String

Get a string value from the Toml document, using a path like described in the section about paths. If the value cannot be found, or is not a string, the default value will be returned. Defaults to an empty string.

### get_string_arr(path: String, default: Array[String] = []) -> Array[String]

Get an array of strings from the Toml document, using a path like described in the section about paths. If the path cannot be found, or is not an array, the default value will be returned. Will only return string values, as explained in the section about Array functions.

### get_int(path: String, default: int = 0) -> int

Get an int value from the Toml document, using a path like described in the section about paths. If the value cannot be found, or is not an int, the default value will be returned. Defaults to 0.

### get_int_arr(path: String, default: Array[int] = []) -> Array[int]

Get an array of ints from the Toml document, using a path like described in the section about paths. If the path cannot be found, or is not an array, the default value will be returned. Will only return int values, as explained in the section about Array functions.

### get_float(path: String, default: float = 0.0) -> float

Get a float value from the Toml document, using a path like described in the section about paths. If the value cannot be found, or is not a float, the default value will be returned. Defaults to 0.0. `inf`, `-inf` and `nan` are supported.

### get_float_arr(path: String, default: Array[float] = []) -> Array[float]

Get an array of floats from the Toml document, using a path like described in the section about paths. If the path cannot be found, or is not an array, the default value will be returned. Will only return float values, as explained in the section about Array functions.

### get_bool(path: String, default: bool = false) -> bool

Get a bool value from the Toml document, using a path like described in the section about paths. If the value cannot be found, or is not a bool, the default value will be returned. Defaults to false.

### get_bool_arr(path: String, default: Array[bool] = []) -> Array[bool]

Get an array of bools from the Toml document, using a path like described in the section about paths. If the path cannot be found, or is not an array, the default value will be returned. Will only return bool values, as explained in the section about Array functions.

### get_array(path: String, default: Array = []) -> Array

Get an array of all values from the Toml document, using a path like described in the section about paths. If the path cannot be found, or is not an array, the default value will be returned. When the array contains other arrays or tables, all of the content will be returned. Dates and times are returned as strings.

```toml
[[plugin]]
name = "Forward"

[[plugin]]
name = "Backward"
```

```gdscript
var plugins: Array = reader.get_array("plugin")
```

The plugins variable will be an array of Dictionaries.

### get_table(path: String, default: Dictionary = {}) -> Dictionary

Returns a Dictionary of all values in the table, including nested Dictionaries and Arrays. Dates and times are returned as strings. If the path cannot be found, or is not a table, the default value will be returned. Use an empty path to get the whole document.

### get_table_keys(path: String, default: Array[String] = []) -> Array[String]

Returns an array of strings containing all the keys of a TOML table. If the path cannot be found, or is not a table, the default value will be returned. Use an empty path to get the top-level keys of the document.

```toml
[plugins]
forward = true
backward = false
```

```gdscript
var plugins: Array[String] = reader.get_table_keys("plugins")
```

The plugins array will look like: `["backward", "forward"]`. The keys are sorted alphabetically, not in the order of the file.

### get_instance(path: String, script: Script) -> TomlSerializable

Creates an instance of a class that extends TomlSerializable, and fills it from the table at the given path. See the section about TomlSerializable.

```gdscript
var player: Player = reader.get_instance("player", Player)
```

Returns null when the path cannot be found, is not a table, or the class cannot be created. Values that cannot be read keep their default values. An empty path reads from the root table.

### fill_instance(path: String, instance: TomlSerializable) -> bool

Fills an existing instance from the table at the given path. Variables that are missing from the table keep their current value. This is useful when other code already has a reference to the object, or for layered settings:

```gdscript
var settings := Settings.new()
defaults_reader.fill_instance("", settings)   # all settings
user_reader.fill_instance("", settings)       # only the ones the player changed
```

Returns true when every value in the table was read. Returns false when the path cannot be found, or a value could not be read, fully or partly. The other values are still set. Unknown keys do not make it return false.

## TomlWriter API

### Constructor

The constructor has no parameters. It creates an instance of the TomlWriter. TomlWriter inherits from RefCounted, so Godot will manage the memory for you.

### enable_log(enable: bool)

Set to true to turn on logging for this instance of TomlWriter. See the section about logging. Use the "gdtoml/logging" project setting to turn on and off logging globally. The Toml autoload has a function for getting the settings value. Use it like this:

```gdscript
var writer: TomlWriter = TomlWriter.new()
writer.enable_log(Toml.enable_logging())
```

### serialize(prune: bool = true) -> String

Serializes all the values added to the document via the `set_` functions, to a Godot String. The String can be written to a file using Godot's FileAccess API. When `prune` is true, any empty arrays and tables will be left out of the output. Useful for outputting a clean and tidy TOML. Pruning only affects the output: the values stored in the writer are not changed.

### set_string(path: String, value: String) -> bool

Set a String value at a given path. Any missing tables along the path will be created. If the path already holds a value, it is replaced, even when the old value has a different type. When a value of a different type is replaced, for example a whole table replaced by a single value, it is logged as a warning.

Returns true when the value was stored. Returns false, and stores nothing, when:

- The path is empty or has an empty part, such as `""`, `"a..b"` or `"a."`.
- The path is not a valid path, such as `"a["`.
- The path contains an array accessor, such as `"settings.options[1]"`.
- A part of the path already holds a value that is not a table. For example `"settings.width.px"` when `settings.width` is an int.

A failed call does not create any tables along the path.

```gdscript
var writer: TomlWriter = TomlWriter.new()
writer.set_string("grandparent.parent.child.name", "Bernard")
```

Will produce the following TOML:

```toml
[grandparent.parent.child]
name = "Bernard"
```

If you later call `writer.set_string("grandparent.name", "Laverne")`, the TOML will look like this:

```toml
[grandparent]
name = "Laverne"

[grandparent.parent.child]
name = "Bernard"
```

### set_int(path: String, value: int) -> bool

Set an int value at a given path. See `set_string` for a more detailed description.

### set_float(path: String, value: float) -> bool

Set a float value at a given path. The value is always stored as a float, so `set_float("x", 5)` is stored as `5.0`. `INF`, `-INF` and `NAN` are supported. See `set_string` for a more detailed description.

### set_bool(path: String, value: bool) -> bool

Set a bool value at a given path. See `set_string` for a more detailed description.

### set_array(path: String, value: Array) -> bool

Store an array at a given path. The array may contain any of the supported value types, including nested arrays and Dictionaries. See the section about supported values below, and `set_string` for how paths are handled.

Values that cannot be stored in TOML are skipped, and logged. The rest of the array is stored, and the function returns true. If none of the values can be stored, nothing is stored and the function returns false. An empty array is stored as an empty array.

```gdscript
writer.set_array("items", [1, Vector2(1, 2), "sword"])
```

Stores `items = [ 1, "sword" ]`, and logs `Skipped 'items[1]': Vector2 cannot be stored in TOML.`

### set_table(path: String, value: Dictionary) -> bool

Store a Dictionary as a table at a given path. An existing table at the path is replaced, not merged. Use the other `set_` functions to add single values to an existing table.

Keys can be String, StringName, int or float. Keys of other types are skipped. All keys are stored as strings, so `1` becomes `"1"`. If two keys become the same string, like `1` and `"1"`, only one of them is kept, and a warning is logged.

Unsupported keys and values are skipped and logged, like with `set_array`. If nothing can be stored, nothing is stored and the function returns false.

An empty path replaces the whole document:

```gdscript
writer.set_table("", reader.get_table(""))
```

`set_table("", {})` clears the document.

### set_instance(path: String, instance: TomlSerializable) -> bool

Stores an object that extends TomlSerializable as a table at the given path. See the section about TomlSerializable for what is written. Like `set_table`, it replaces an existing table, and an empty path replaces the whole document.

Returns false, and stores nothing, when the instance is null, the path is invalid, or none of the variables could be stored.

TomlSerializable objects can also be stored in Arrays and Dictionaries passed to `set_array` and `set_table`.

### Supported values

`set_array` and `set_table` can store these Godot types, at any depth:

| Godot type | TOML |
|---|---|
| bool | boolean |
| int | integer |
| float | float |
| String, StringName | string |
| Array | array |
| Dictionary | table |
| PackedInt32Array, PackedInt64Array | array of integers |
| PackedFloat32Array, PackedFloat64Array | array of floats |
| PackedStringArray | array of strings |
| TomlSerializable | table, see the section about TomlSerializable |

Everything else is skipped, including `null`, other objects, vectors, colors, `PackedByteArray`, `PackedVector2Array`, `PackedVector3Array`, `PackedVector4Array` and `PackedColorArray`. TOML has no type for these, and gdtoml does not decide how your data should be represented. See the Toml autoload for examples of how to convert vectors. For `PackedByteArray`, consider storing `Marshalls.raw_to_base64(bytes)` as a string.

A nested array or table is always stored, even when some of its values were skipped. If all of its values were skipped, it is stored empty, and `serialize()` leaves it out unless pruning is turned off.

Notes on packed arrays:

- **PackedFloat32Array** holds 32-bit floats, which cannot represent every decimal exactly. `0.1` is stored as `0.10000000149011612`, which is the exact value the array holds. Values like `0.5` and `2.0` are stored exactly.
- **Passing a packed array directly to `set_array`**: Godot converts it to an Array before gdtoml receives it. A `PackedByteArray` passed this way is therefore stored as an array of ints, and a `PackedVector2Array` becomes an array of Vector2, which are skipped. Inside an Array or Dictionary, only the packed types in the table above are supported.
- To read a packed array back, convert the typed array: `PackedInt32Array(reader.get_int_arr("path"))`.

## TomlSerializable

TomlSerializable lets you write and read whole objects, instead of one value at a time. Inherit from it, and every variable in your script is written and read, including `@export` variables. Constants and static variables are not.

```gdscript
class_name Player
extends TomlSerializable

var name := ""
var health := 100
var weapon: Weapon                 # Weapon also extends TomlSerializable
var inventory: Array[Item] = []    # Item also extends TomlSerializable
```

```gdscript
# Writing
var writer := TomlWriter.new()
writer.set_instance("player", player)

# Reading
var reader := TomlReader.new()
reader.try_parse(text)
var player: Player = reader.get_instance("player", Player)
```

Writes:

```toml
[player]
health = 100
name = "Bernard"

[player.weapon]
damage = 7
name = "Sword"

[[player.inventory]]
count = 3
name = "Potion"
```

### What is written

| Variable | Written as |
|---|---|
| A supported type, see "Supported values" | the value |
| Another TomlSerializable | a nested table |
| An Array or Dictionary of TomlSerializable | an array of tables, or a table of tables |
| `null` | left out, because TOML has no null |
| Anything else, like `Vector2` or a `Node` | passed to `_to_toml()`, see below |
| An unsupported value inside an Array or Dictionary | left out, and logged. See "Hooks only get the class's own variables" |

A typed Array or Dictionary of an unsupported type, like `Array[Vector2]`, is passed to `_to_toml()` as a whole.

If two objects refer to each other, the reference back is left out, and logged. Otherwise they would be written forever.

### What is read

- Variables that are missing from the TOML keep the value they have. New variables in a class get their default value when an older save file is loaded.
- Keys in the TOML that the class has no variable for are ignored. They are logged when logging is enabled.
- A nested object variable that is `null`, like `var weapon: Weapon`, is created from its class. The class must have a `class_name`, and its `_init()` must not take arguments.
- A nested object variable that already holds an object, like `var weapon := Weapon.new()`, is filled instead.
- Typed arrays and dictionaries keep their type. Objects in an `Array[Item]` are created as `Item`. Keys of a `Dictionary[int, String]` are written as strings, and turned back into ints.
- The types must match exactly, like in the `get_` functions. A TOML int is not read into a float variable. Values that don't match are passed to `_from_toml()`, see below.

TOML does not store class names. A table can be read into any class, and only the variables with matching names are set.

### Optional methods

Override these in your class when you need them. They are all optional.

```gdscript
# Variables that are not written or read.
func _toml_exclude_props() -> PackedStringArray:
    return ["cached_target", "spawn_timer"]

# Called when writing a value TOML cannot store.
# Return a value TOML can store, or null to leave the variable out.
func _to_toml(property: StringName, value: Variant) -> Variant:
    match property:
        &"position": return Toml.from_vec2(value)
        &"texture": return value.resource_path
    return null

# Called when a TOML value does not match the type of the variable.
# Return the converted value, or null to keep the current value.
func _from_toml(property: StringName, value: Variant) -> Variant:
    match property:
        &"position": return Toml.to_vec2(value)
        &"texture": return load(value)
    return null
```

`_to_toml()` and `_from_toml()` are only called for values gdtoml cannot handle by itself. Every other variable is written and read without them.

### Hooks only get the class's own variables

The hooks are called for the variables of the class, and nothing else. A value inside an Array or a Dictionary is never passed to them. If a Dictionary holds a `Vector3`, the `Vector3` is left out, and logged.

The reason is reading: a variable has a declared type, so gdtoml knows when a TOML value doesn't match it and calls `_from_toml()`. A value inside a Dictionary has no declared type, so an array like `[1.0, 2.0, 3.0]` is read back as an array, and there is never a reason to call the hook.

Use a class that extends TomlSerializable instead of a Dictionary. Each class has its own hooks, so two variables with the same name in different classes don't clash:

```gdscript
class_name Waypoint
extends TomlSerializable

var name := ""
var position := Vector3.ZERO    # handled by Waypoint's hooks

func _to_toml(property: StringName, value: Variant) -> Variant:
    if property == &"position": return Toml.from_vec3(value)
    return null

func _from_toml(property: StringName, value: Variant) -> Variant:
    if property == &"position": return Toml.to_vec3(value)
    return null
```

```gdscript
class_name Route
extends TomlSerializable

var position := Vector2.ZERO          # handled by Route's hooks
var waypoints: Array[Waypoint] = []   # each position handled by Waypoint's hooks
```

The TOML looks the same as with an array of Dictionaries, and the values come back with the right types.

## Toml

The Toml autoload registers with your project when you enable the gdtoml addon. Its purpose is to give you some utility functions for making it easier to work with TomlWriter and TomlReader. It has functions for:

- `enable_logging() -> bool`: Returns the value from "gdtoml/logging" in Project Settings.
- `parse_file(reader: TomlReader, paths: Array[String]) -> int`: Loads and parses the first file in `paths` that exists and contains valid TOML. Returns `OK`, or `ERR_CANT_OPEN` when none of the files could be loaded and parsed.

There are also a couple of example functions for working with vectors. TOML does not carry any information about what data type each of the values represent in your project. A data type such as a Vector can be represented in several different ways. gdtoml does not make any decisions for you for how to interpret your data. Feel free to extend the Toml class with any functions you might need for reading and writing data types.

- `from_vec2(vec: Vector2) -> Array`, `to_vec2(arr: Array) -> Vector2`
- `from_vec2i(vec: Vector2i) -> Array`, `to_vec2i(arr: Array) -> Vector2i`
- `from_vec3(vec: Vector3) -> Array`, `to_vec3(arr: Array) -> Vector3`
- `from_vec3i(vec: Vector3i) -> Array`, `to_vec3i(arr: Array) -> Vector3i`

The `to_` functions return a zero vector when the array has the wrong number of values.

```gdscript
writer.set_array("player.position", Toml.from_vec2(player.position))
# ...
player.position = Toml.to_vec2(reader.get_float_arr("player.position"))
```

# For development

The godot-cpp project is needed for letting gdtoml know about the Godot API. It's included as a git sub module, and must be initialized like this: `git submodule update --init --recursive`

Depending on your choice of IDE, you might need to build the `compile_commands.json` file. Editors such as Sublime Text require this file to give you code completion hints. Build the file like this: `scons compiledb`. Build it again whenever godot-cpp, the include paths or the defines change. An outdated file makes the editor report missing headers and types, even though the project builds.

## Tests

`godot/new_script.gd` tests every function of TomlReader, TomlWriter, TomlSerializable and the Toml autoload. The classes it uses for the TomlSerializable tests are in `godot/tests/`. It is attached to the main scene, so running the project runs the tests. Failures are printed, followed by a summary per section. Set `SHOW_LOGS` at the top of the script to true to see gdtoml's log messages while the tests run.

From the command line, build the addon and run the tests headless. The `--import` step lets Godot find the test classes by their `class_name`. It is only needed when a class is added or renamed, or the `.godot` folder is new:

```
scons target=template_debug install
.godot-editor/Godot_v4.7.2-stable_linux.x86_64 --headless --path godot --import
.godot-editor/Godot_v4.7.2-stable_linux.x86_64 --headless --path godot
```

In headless mode, the process exits with code 1 when a test fails, so it can be used in CI.
