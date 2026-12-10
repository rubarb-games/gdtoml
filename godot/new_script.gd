extends Node

# Tests for every function in TomlReader, TomlWriter and the Toml autoload.
#
# Run the main scene, or from the project root:
#   .godot-editor/Godot_v4.7.2-stable_linux.x86_64 --headless --path godot
# In headless mode the process quits when the tests are done, with exit
# code 1 if any test failed.
#
# Only failures are printed, followed by a summary per section.

# Set to true to see what gdtoml logs while the tests run.
const SHOW_LOGS := false

var _section := ""
var _section_passed := 0
var _section_failed := 0
var _passed := 0
var _failed := 0


func _ready() -> void:
	test_reader_before_parse()
	test_reader_try_parse()
	test_reader_exists()
	test_reader_get_string()
	test_reader_get_int()
	test_reader_get_float()
	test_reader_get_bool()
	test_reader_typed_arrays()
	test_reader_get_array()
	test_reader_get_table()
	test_reader_get_table_keys()
	test_reader_logging()

	test_writer_serialize()
	test_writer_scalars()
	test_writer_multiline_strings()
	test_writer_paths()
	test_writer_overwrite()
	test_writer_set_array()
	test_writer_set_table()
	test_writer_set_table_root()
	test_writer_packed_arrays()
	test_writer_logging()
	test_round_trip()

	test_serializable_write()
	test_serializable_read()
	test_serializable_fill()
	test_serializable_round_trip()
	test_serializable_nested_hooks()
	test_serializable_logging()

	test_toml_parse_file()
	test_toml_vectors()

	_end_section()
	print("")
	print("%d passed, %d failed" % [_passed, _failed])

	if DisplayServer.get_name() == "headless":
		get_tree().quit(1 if _failed > 0 else 0)


# ---------------------------------------------------------------------------
# Test data
# ---------------------------------------------------------------------------

static func test_doc() -> String:
	return "\n".join([
		'str = "hello"',
		'empty_str = ""',
		'unicode = "blåbærsyltetøy ✓"',
		'multiline = """',
		'line one',
		'line two"""',
		'int = 42',
		'negative = -17',
		'hex = 0xFF',
		'int_max = 9223372036854775807',
		'int_min = -9223372036854775808',
		'float = 2.5',
		'float_whole = 25.0',
		'exponent = 1e3',
		'pos_inf = inf',
		'neg_inf = -inf',
		'not_a_number = nan',
		'yes = true',
		'no = false',
		'date = 1979-05-27',
		'time = 07:32:00',
		'datetime = 1979-05-27T07:32:00Z',
		'1 = "integer key"',
		'"dotted.key" = "dotted"',
		'',
		'[arrays]',
		'strings = ["a", "b"]',
		'ints = [1, 2, 3]',
		'floats = [1.5, 2.5]',
		'bools = [true, false]',
		'mixed = [1, 2.5, true, "x", [1, 2], { a = 1 }, 1979-05-27]',
		'empty = []',
		'nested = [[1, 2], [3]]',
		'',
		'[table]',
		'a = 1',
		'b = "two"',
		'',
		'[table.inner]',
		'c = true',
		'',
		'[[enemy]]',
		'name = "Peasant"',
		'',
		'[[enemy]]',
		'name = "Accountant"',
	])


func new_reader(content: String = test_doc()) -> TomlReader:
	var reader := TomlReader.new()
	reader.enable_log(SHOW_LOGS)
	check(reader.try_parse(content), "test document parses")
	return reader


func new_writer() -> TomlWriter:
	var writer := TomlWriter.new()
	writer.enable_log(SHOW_LOGS)
	return writer


# Parses the writer's output, so tests can check what was stored.
func read_back(writer: TomlWriter, prune: bool = true) -> TomlReader:
	var reader := TomlReader.new()
	reader.enable_log(SHOW_LOGS)
	var text := writer.serialize(prune)
	if not reader.try_parse(text):
		fail("serialize() output parses", "could not parse:\n%s" % text)
	return reader


# ---------------------------------------------------------------------------
# TomlReader
# ---------------------------------------------------------------------------

func test_reader_before_parse() -> void:
	section("TomlReader before try_parse")
	var reader := TomlReader.new()
	reader.enable_log(SHOW_LOGS)

	check_eq(reader.exists("a"), false, "exists")
	check_eq(reader.get_string("a"), "", "get_string default")
	check_eq(reader.get_string("a", "def"), "def", "get_string custom default")
	check_eq(reader.get_int("a"), 0, "get_int default")
	check_eq(reader.get_int("a", 7), 7, "get_int custom default")
	check_eq(reader.get_float("a"), 0.0, "get_float default")
	check_eq(reader.get_float("a", 1.5), 1.5, "get_float custom default")
	check_eq(reader.get_bool("a"), false, "get_bool default")
	check_eq(reader.get_bool("a", true), true, "get_bool custom default")
	check_eq(reader.get_string_arr("a"), [], "get_string_arr default")
	check_eq(reader.get_int_arr("a"), [], "get_int_arr default")
	check_eq(reader.get_float_arr("a"), [], "get_float_arr default")
	check_eq(reader.get_bool_arr("a"), [], "get_bool_arr default")
	check_eq(reader.get_array("a"), [], "get_array default")
	check_eq(reader.get_array("a", [1]), [1], "get_array custom default")
	check_eq(reader.get_table("a"), {}, "get_table default")
	check_eq(reader.get_table("a", {"x": 1}), {"x": 1}, "get_table custom default")
	check_eq(reader.get_table_keys("a"), [], "get_table_keys default")
	check_eq(reader.exists(""), false, "exists: root before parse")
	check_eq(reader.get_table("", {"x": 1}), {"x": 1}, "get_table: root before parse")
	check_eq(reader.get_table_keys("", ["def"] as Array[String]), ["def"], "get_table_keys: root before parse")


func test_reader_try_parse() -> void:
	section("TomlReader.try_parse")
	var reader := TomlReader.new()
	reader.enable_log(SHOW_LOGS)

	check_eq(reader.try_parse(test_doc()), true, "valid document")
	check_eq(reader.exists("str"), true, "valid document is readable")

	check_eq(reader.try_parse("a = 1\nb = 2"), true, "second document")
	check_eq(reader.exists("str"), false, "second document replaces the first")
	check_eq(reader.get_int("a"), 1, "second document is readable")

	check_eq(reader.try_parse("this is not toml"), false, "invalid document")
	check_eq(reader.exists("a"), false, "failed parse discards the previous document")
	check_eq(reader.get_int("a", -1), -1, "getters return defaults after a failed parse")

	check_eq(reader.try_parse("a = 1\na = 2"), false, "duplicate key is invalid")
	check_eq(reader.try_parse("a = "), false, "missing value is invalid")
	check_eq(reader.try_parse("[a]\n[a]"), false, "duplicate table is invalid")

	check_eq(reader.try_parse(""), true, "empty document")
	check_eq(reader.get_table_keys("", ["def"] as Array[String]), [], "empty document: root has no keys")
	check_eq(reader.get_table("", {"x": 1}), {}, "empty document: root is an empty table")
	check_eq(reader.exists(""), true, "empty document: root exists")
	check_eq(reader.try_parse("# only a comment\n"), true, "comment-only document")


func test_reader_exists() -> void:
	section("TomlReader.exists")
	var reader := new_reader()

	check_eq(reader.exists("str"), true, "top-level key")
	check_eq(reader.exists("table"), true, "table")
	check_eq(reader.exists("table.inner.c"), true, "nested key")
	check_eq(reader.exists("arrays.ints"), true, "array")
	check_eq(reader.exists("arrays.ints[0]"), true, "array element")
	check_eq(reader.exists("arrays.ints[3]"), false, "array index out of range")
	check_eq(reader.exists("enemy[1].name"), true, "key in array of tables")
	check_eq(reader.exists("1"), true, "integer key")
	check_eq(reader.exists("missing"), false, "missing key")
	check_eq(reader.exists("table.missing"), false, "missing nested key")
	check_eq(reader.exists("str.child"), false, "path through a string")
	check_eq(reader.exists(""), true, "empty path is the root table")
	check_eq(reader.exists("a["), false, "invalid path")
	check_eq(reader.exists("dotted.key"), false, "a key with a dot is not reachable with a path")


func test_reader_get_string() -> void:
	section("TomlReader.get_string")
	var reader := new_reader()

	check_eq(reader.get_string("str"), "hello", "string")
	check_eq(reader.get_string("empty_str", "def"), "", "empty string is not replaced by the default")
	check_eq(reader.get_string("unicode"), "blåbærsyltetøy ✓", "unicode")
	check_eq(reader.get_string("multiline"), "line one\nline two", "multi-line string")
	check_eq(reader.get_string("table.b"), "two", "nested")
	check_eq(reader.get_string("arrays.strings[1]"), "b", "array element")
	check_eq(reader.get_string("enemy[1].name"), "Accountant", "array of tables")
	check_eq(reader.get_string("1"), "integer key", "integer key")

	check_eq(reader.get_string("missing"), "", "missing: default")
	check_eq(reader.get_string("missing", "def"), "def", "missing: custom default")
	check_eq(reader.get_string("int", "def"), "def", "int is not a string")
	check_eq(reader.get_string("yes", "def"), "def", "bool is not a string")
	check_eq(reader.get_string("date", "def"), "def", "date is not a string")
	check_eq(reader.get_string("table", "def"), "def", "table is not a string")
	check_eq(reader.get_string("arrays.strings", "def"), "def", "array is not a string")
	check_eq(reader.get_string("", "def"), "def", "empty path")


func test_reader_get_int() -> void:
	section("TomlReader.get_int")
	var reader := new_reader()

	check_eq(reader.get_int("int"), 42, "int")
	check_eq(reader.get_int("negative"), -17, "negative")
	check_eq(reader.get_int("hex"), 255, "hexadecimal")
	check_eq(reader.get_int("int_max"), 9223372036854775807, "int64 max")
	check_eq(reader.get_int("int_min"), -9223372036854775807 - 1, "int64 min")
	check_eq(reader.get_int("arrays.ints[2]"), 3, "array element")
	check_eq(reader.get_int("table.a"), 1, "nested")

	check_eq(reader.get_int("missing"), 0, "missing: default")
	check_eq(reader.get_int("missing", 7), 7, "missing: custom default")
	check_eq(reader.get_int("float_whole", 7), 7, "whole float is not an int")
	check_eq(reader.get_int("float", 7), 7, "float is not an int")
	check_eq(reader.get_int("yes", 7), 7, "bool is not an int")
	check_eq(reader.get_int("str", 7), 7, "string is not an int")
	check_eq(reader.get_int("table", 7), 7, "table is not an int")


func test_reader_get_float() -> void:
	section("TomlReader.get_float")
	var reader := new_reader()

	check_eq(reader.get_float("float"), 2.5, "float")
	check_eq(reader.get_float("float_whole"), 25.0, "whole float")
	check_eq(reader.get_float("exponent"), 1000.0, "exponent")
	check_eq(reader.get_float("pos_inf"), INF, "inf")
	check_eq(reader.get_float("neg_inf"), -INF, "-inf")
	check(is_nan(reader.get_float("not_a_number")), "nan")
	check_eq(reader.get_float("arrays.floats[1]"), 2.5, "array element")

	check_eq(reader.get_float("missing"), 0.0, "missing: default")
	check_eq(reader.get_float("missing", 1.5), 1.5, "missing: custom default")
	check_eq(reader.get_float("int", 1.5), 1.5, "int is not a float")
	check_eq(reader.get_float("yes", 1.5), 1.5, "bool is not a float")
	check_eq(reader.get_float("str", 1.5), 1.5, "string is not a float")


func test_reader_get_bool() -> void:
	section("TomlReader.get_bool")
	var reader := new_reader()

	check_eq(reader.get_bool("yes"), true, "true")
	check_eq(reader.get_bool("no", true), false, "false is not replaced by the default")
	check_eq(reader.get_bool("arrays.bools[0]"), true, "array element")
	check_eq(reader.get_bool("table.inner.c"), true, "nested")

	check_eq(reader.get_bool("missing"), false, "missing: default")
	check_eq(reader.get_bool("missing", true), true, "missing: custom default")
	check_eq(reader.get_bool("int", true), true, "int is not a bool")
	check_eq(reader.get_bool("str", true), true, "string is not a bool")


func test_reader_typed_arrays() -> void:
	section("TomlReader.get_*_arr")
	var reader := new_reader()

	# Matching arrays
	check_eq(reader.get_string_arr("arrays.strings"), ["a", "b"], "get_string_arr")
	check_eq(reader.get_int_arr("arrays.ints"), [1, 2, 3], "get_int_arr")
	check_eq(reader.get_float_arr("arrays.floats"), [1.5, 2.5], "get_float_arr")
	check_eq(reader.get_bool_arr("arrays.bools"), [true, false], "get_bool_arr")

	# Return types are typed arrays
	check_eq(reader.get_string_arr("arrays.strings").get_typed_builtin(), TYPE_STRING, "get_string_arr returns Array[String]")
	check_eq(reader.get_int_arr("arrays.ints").get_typed_builtin(), TYPE_INT, "get_int_arr returns Array[int]")
	check_eq(reader.get_float_arr("arrays.floats").get_typed_builtin(), TYPE_FLOAT, "get_float_arr returns Array[float]")
	check_eq(reader.get_bool_arr("arrays.bools").get_typed_builtin(), TYPE_BOOL, "get_bool_arr returns Array[bool]")

	# Mixed arrays: values of other types are left out
	check_eq(reader.get_string_arr("arrays.mixed"), ["x"], "get_string_arr skips other types")
	check_eq(reader.get_int_arr("arrays.mixed"), [1], "get_int_arr skips other types")
	check_eq(reader.get_float_arr("arrays.mixed"), [2.5], "get_float_arr skips other types")
	check_eq(reader.get_bool_arr("arrays.mixed"), [true], "get_bool_arr skips other types")
	check_eq(reader.get_float_arr("arrays.ints"), [], "get_float_arr skips ints")
	check_eq(reader.get_int_arr("arrays.floats"), [], "get_int_arr skips floats")
	check_eq(reader.get_int_arr("arrays.nested"), [], "get_int_arr skips nested arrays")

	# An empty array is returned as an empty array, not as the default
	var def_str: Array[String] = ["def"]
	check_eq(reader.get_string_arr("arrays.empty", def_str), [], "empty array is not replaced by the default")

	# Not an array
	check_eq(reader.get_string_arr("missing"), [], "missing: default")
	check_eq(reader.get_string_arr("missing", def_str), ["def"], "missing: custom default")
	check_eq(reader.get_string_arr("str", def_str), ["def"], "string is not an array")
	check_eq(reader.get_string_arr("table", def_str), ["def"], "table is not an array")
	var def_int: Array[int] = [9]
	check_eq(reader.get_int_arr("int", def_int), [9], "get_int_arr: int is not an array")
	var def_float: Array[float] = [9.5]
	check_eq(reader.get_float_arr("float", def_float), [9.5], "get_float_arr: float is not an array")
	var def_bool: Array[bool] = [true]
	check_eq(reader.get_bool_arr("no", def_bool), [true], "get_bool_arr: bool is not an array")

	# Element of an array of arrays
	check_eq(reader.get_int_arr("arrays.nested[0]"), [1, 2], "nested array by index")


func test_reader_get_array() -> void:
	section("TomlReader.get_array")
	var reader := new_reader()

	check_eq(reader.get_array("arrays.ints"), [1, 2, 3], "ints")
	check_eq(reader.get_array("arrays.mixed"),
		[1, 2.5, true, "x", [1, 2], {"a": 1}, "1979-05-27"],
		"mixed types, nested array, inline table, date as string")
	check_eq(reader.get_array("arrays.nested"), [[1, 2], [3]], "array of arrays")
	check_eq(reader.get_array("enemy"), [{"name": "Peasant"}, {"name": "Accountant"}], "array of tables")
	check_eq(reader.get_array("arrays.empty", [1]), [], "empty array is not replaced by the default")

	check_eq(reader.get_array("missing"), [], "missing: default")
	check_eq(reader.get_array("missing", [1]), [1], "missing: custom default")
	check_eq(reader.get_array("str", [1]), [1], "string is not an array")
	check_eq(reader.get_array("table", [1]), [1], "table is not an array")

	var dates := new_reader("arr = [1979-05-27, 07:32:00, 1979-05-27T07:32:00Z, 1979-05-27T07:32:00.5-02:00]")
	check_eq(dates.get_array("arr"),
		["1979-05-27", "07:32:00", "1979-05-27T07:32:00Z", "1979-05-27T07:32:00.5-02:00"],
		"dates and times become strings")


func test_reader_get_table() -> void:
	section("TomlReader.get_table")
	var reader := new_reader()

	check_eq(reader.get_table("table"), {"a": 1, "b": "two", "inner": {"c": true}}, "table with nested table")
	check_eq(reader.get_table("table.inner"), {"c": true}, "nested table")
	check_eq(reader.get_table("arrays.mixed[5]"), {"a": 1}, "inline table in an array")
	check_eq(reader.get_table("enemy[0]"), {"name": "Peasant"}, "table in an array of tables")

	check_eq(reader.get_table("missing"), {}, "missing: default")
	check_eq(reader.get_table("missing", {"x": 1}), {"x": 1}, "missing: custom default")
	check_eq(reader.get_table("str", {"x": 1}), {"x": 1}, "string is not a table")
	check_eq(reader.get_table("enemy", {"x": 1}), {"x": 1}, "array of tables is not a table")
	# 22 top-level values, plus the tables arrays, table and enemy
	check_eq(reader.get_table("").size(), 22 + 3, "empty path is the root table")
	check_eq(reader.get_table("")["table"], reader.get_table("table"), "root table contains the nested tables")
	check_eq(reader.get_table("")["str"], "hello", "root table contains the top-level values")

	var dates := new_reader("[t]\nd = 1979-05-27\nt = 07:32:00")
	check_eq(dates.get_table("t"), {"d": "1979-05-27", "t": "07:32:00"}, "dates and times become strings")

	var empty := new_reader("[t]")
	check_eq(empty.get_table("t", {"x": 1}), {}, "empty table is not replaced by the default")


func test_reader_get_table_keys() -> void:
	section("TomlReader.get_table_keys")
	var reader := new_reader()

	check_eq(sorted(reader.get_table_keys("table")), ["a", "b", "inner"], "table")
	check_eq(reader.get_table_keys("table").get_typed_builtin(), TYPE_STRING, "returns Array[String]")
	check_eq(reader.get_table_keys("table.inner"), ["c"], "nested table")
	check_eq(reader.get_table_keys("enemy[1]"), ["name"], "table in an array of tables")

	var def: Array[String] = ["def"]
	check_eq(reader.get_table_keys("missing"), [], "missing: default")
	check_eq(reader.get_table_keys("missing", def), ["def"], "missing: custom default")
	check_eq(reader.get_table_keys("str", def), ["def"], "string is not a table")
	check_eq(reader.get_table_keys("arrays", def).has("ints"), true, "table of arrays")

	var keys := new_reader('1 = "a"\n"dotted.key" = "b"\n"with space" = "c"')
	check_eq(sorted(keys.get_table_keys("", def)), ["1", "dotted.key", "with space"], "empty path gives the root keys")
	check_eq(sorted(reader.get_table_keys("")).slice(0, 4), ["1", "arrays", "date", "datetime"], "root keys include tables and values")
	check_eq(reader.get_table_keys("").size(), 22 + 3, "root keys: every top-level key")

	var nested := new_reader('[t]\n1 = "a"\n"dotted.key" = "b"\n"with space" = "c"')
	check_eq(sorted(nested.get_table_keys("t")), ["1", "dotted.key", "with space"], "integer, dotted and quoted keys")


func test_reader_logging() -> void:
	section("TomlReader.enable_log")
	# Logging must not change any results. Run a few failing lookups with
	# logging on and off and compare.
	for enabled: bool in [true, false]:
		var reader := TomlReader.new()
		reader.enable_log(enabled and SHOW_LOGS)
		check_eq(reader.try_parse("a = "), false, "invalid document (log %s)" % enabled)
		check_eq(reader.try_parse(test_doc()), true, "valid document (log %s)" % enabled)
		check_eq(reader.exists("missing"), false, "missing key (log %s)" % enabled)
		check_eq(reader.get_int("str", 3), 3, "wrong type (log %s)" % enabled)
		check_eq(reader.get_int_arr("arrays.mixed"), [1], "skipped values (log %s)" % enabled)


# ---------------------------------------------------------------------------
# TomlWriter
# ---------------------------------------------------------------------------

func test_writer_serialize() -> void:
	section("TomlWriter.serialize")

	check_eq(new_writer().serialize(), "", "empty writer")
	check_eq(new_writer().serialize(false), "", "empty writer, no pruning")

	var writer := new_writer()
	writer.set_int("a", 1)
	writer.set_array("empty_arr", [])
	writer.set_table("empty_tbl", {})
	writer.set_table("outer", {"inner": {}})

	var pruned := read_back(writer)
	check_eq(pruned.exists("empty_arr"), false, "prune removes empty arrays")
	check_eq(pruned.exists("empty_tbl"), false, "prune removes empty tables")
	check_eq(pruned.exists("outer"), false, "prune removes tables that only hold empty tables")
	check_eq(pruned.get_int("a"), 1, "prune keeps values")

	var kept := read_back(writer, false)
	check_eq(kept.exists("empty_arr"), true, "no pruning keeps empty arrays")
	check_eq(kept.exists("empty_tbl"), true, "no pruning keeps empty tables")
	check_eq(kept.exists("outer.inner"), true, "no pruning keeps nested empty tables")

	check_eq(writer.serialize(), writer.serialize(), "serialize gives the same result twice")
	check_eq(read_back(writer, false).exists("empty_arr"), true, "pruning does not change the stored data")


func test_writer_scalars() -> void:
	section("TomlWriter.set_string/int/float/bool")
	var writer := new_writer()

	check_eq(writer.set_string("str", "hello"), true, "set_string")
	check_eq(writer.set_string("empty", ""), true, "set_string empty")
	check_eq(writer.set_string("unicode", "blåbærsyltetøy ✓"), true, "set_string unicode")
	check_eq(writer.set_string("multiline", "line one\nline two"), true, "set_string multi-line")
	check_eq(writer.set_string("escapes", "quote \" backslash \\ tab \t"), true, "set_string with escapes")
	check_eq(writer.set_int("int", 42), true, "set_int")
	check_eq(writer.set_int("negative", -17), true, "set_int negative")
	check_eq(writer.set_int("int_max", 9223372036854775807), true, "set_int int64 max")
	check_eq(writer.set_int("int_min", -9223372036854775807 - 1), true, "set_int int64 min")
	check_eq(writer.set_float("float", 0.1), true, "set_float")
	check_eq(writer.set_float("whole", 25.0), true, "set_float whole number")
	check_eq(writer.set_float("from_int", 5), true, "set_float with an int argument")
	check_eq(writer.set_float("pos_inf", INF), true, "set_float inf")
	check_eq(writer.set_float("neg_inf", -INF), true, "set_float -inf")
	check_eq(writer.set_float("not_a_number", NAN), true, "set_float nan")
	check_eq(writer.set_bool("yes", true), true, "set_bool true")
	check_eq(writer.set_bool("no", false), true, "set_bool false")

	var reader := read_back(writer)
	check_eq(reader.get_string("str"), "hello", "string round trip")
	check_eq(reader.get_string("empty", "def"), "", "empty string round trip")
	check_eq(reader.get_string("unicode"), "blåbærsyltetøy ✓", "unicode round trip")
	check_eq(reader.get_string("multiline"), "line one\nline two", "multi-line round trip")
	check_eq(reader.get_string("escapes"), "quote \" backslash \\ tab \t", "escapes round trip")
	check_eq(reader.get_int("int"), 42, "int round trip")
	check_eq(reader.get_int("negative"), -17, "negative round trip")
	check_eq(reader.get_int("int_max"), 9223372036854775807, "int64 max round trip")
	check_eq(reader.get_int("int_min"), -9223372036854775807 - 1, "int64 min round trip")
	check_eq(reader.get_float("float"), 0.1, "float round trip")
	check_eq(reader.get_float("whole"), 25.0, "whole float is stored as a float")
	check_eq(reader.get_float("from_int"), 5.0, "int argument is stored as a float")
	check_eq(reader.get_float("pos_inf"), INF, "inf round trip")
	check_eq(reader.get_float("neg_inf"), -INF, "-inf round trip")
	check(is_nan(reader.get_float("not_a_number")), "nan round trip")
	check_eq(reader.get_bool("yes"), true, "true round trip")
	check_eq(reader.get_bool("no", true), false, "false round trip")


func test_writer_multiline_strings() -> void:
	section("TomlWriter multi-line strings")
	# TOML trims a newline directly after the opening """, so leading
	# newlines must survive serialize() and a read back.
	var cases := {
		"leading": "\nstarts with a newline",
		"two_leading": "\n\ntwo leading newlines",
		"only_newline": "\n",
		"trailing": "ends with a newline\n",
		"both": "\nwrapped in newlines\n",
		"crlf_first": "\r\nstarts with crlf",
		"quotes": "\nquote \"\"\" inside\n",
	}
	var writer := new_writer()
	for key: String in cases:
		check_eq(writer.set_string(key, cases[key]), true, "set_string %s" % key)
	writer.set_array("arr", ["\nin an array", "plain"])
	writer.set_table("tbl", {"text": "\nin a table"})

	var reader := read_back(writer)
	for key: String in cases:
		check_eq(reader.get_string(key), cases[key], "%s round trip" % key)
	check_eq(reader.get_string_arr("arr"), ["\nin an array", "plain"], "leading newline in an array")
	check_eq(reader.get_string("tbl.text"), "\nin a table", "leading newline in a table")


func test_writer_paths() -> void:
	section("TomlWriter paths")
	var writer := new_writer()

	# Valid paths
	check_eq(writer.set_int("top", 1), true, "top-level key")
	check_eq(writer.set_int("a.b.c", 2), true, "creates nested tables")
	check_eq(writer.set_int("a.b.d", 3), true, "adds to an existing table")
	check_eq(writer.set_int("a.e", 4), true, "adds to a parent table")
	check_eq(writer.set_int("1", 5), true, "integer key")
	check_eq(writer.set_string("with space", "x"), true, "key with a space")

	# Invalid paths: nothing is stored
	check_eq(writer.set_int("", 1), false, "empty path")
	check_eq(writer.set_int(".", 1), false, "only a dot")
	check_eq(writer.set_int("x..y", 1), false, "empty part in the middle")
	check_eq(writer.set_int(".x", 1), false, "empty part at the start")
	check_eq(writer.set_int("x.", 1), false, "empty part at the end")
	check_eq(writer.set_int("x[", 1), false, "unclosed bracket")
	check_eq(writer.set_int("list[1]", 1), false, "array index at the end")
	check_eq(writer.set_int("x.list[0].y", 1), false, "array index in the middle")
	check_eq(writer.set_int("top.child", 1), false, "path through an int")
	check_eq(writer.set_int("a.b.c.d", 1), false, "path through a nested int")
	writer.set_array("arr", [1, 2])
	check_eq(writer.set_int("arr.child", 1), false, "path through an array")
	check_eq(writer.set_array("top.arr", [1]), false, "set_array: path through an int")
	check_eq(writer.set_table("top.tbl", {"a": 1}), false, "set_table: path through an int")
	check_eq(writer.set_array("", [1]), false, "set_array: empty path")

	var reader := read_back(writer, false)
	check_eq(reader.get_int("top"), 1, "top-level key is stored")
	check_eq(reader.get_int("a.b.c"), 2, "nested key is stored")
	check_eq(reader.get_int("a.b.d"), 3, "second nested key is stored")
	check_eq(reader.get_int("a.e"), 4, "key in parent table is stored")
	check_eq(reader.get_int("1"), 5, "integer key is stored")
	check_eq(reader.get_string("with space"), "x", "key with a space is stored")
	check_eq(reader.exists("x"), false, "failed calls leave no empty tables behind")
	check_eq(reader.exists("list"), false, "failed array index call stores nothing")
	check_eq(sorted(reader.get_table_keys("a.b")), ["c", "d"], "failed calls do not change existing tables")


func test_writer_overwrite() -> void:
	section("TomlWriter overwriting")
	var writer := new_writer()

	writer.set_int("v", 1)
	check_eq(writer.set_int("v", 2), true, "same type")
	check_eq(read_back(writer).get_int("v"), 2, "same type: new value is stored")

	check_eq(writer.set_string("v", "text"), true, "int with string")
	check_eq(read_back(writer).get_string("v"), "text", "int with string: new value is stored")

	writer.set_int("t.a", 1)
	writer.set_int("t.b", 2)
	check_eq(writer.set_bool("t", true), true, "table with bool")
	var reader := read_back(writer)
	check_eq(reader.get_bool("t"), true, "table with bool: new value is stored")
	check_eq(reader.exists("t.a"), false, "table with bool: old contents are gone")

	writer.set_array("letters", ["a", "b", "c"])
	check_eq(writer.set_array("letters", ["a", "b", "c", "d"]), true, "array with array")
	check_eq(read_back(writer).get_string_arr("letters"), ["a", "b", "c", "d"], "array with array: new value is stored")

	writer.set_table("tbl", {"a": 1})
	check_eq(writer.set_table("tbl", {"b": 2}), true, "table with table")
	check_eq(read_back(writer).get_table("tbl"), {"b": 2}, "table with table replaces it, it does not merge")

	writer.set_table("merge", {"a": 1})
	check_eq(writer.set_int("merge.b", 2), true, "add a key to a table set with set_table")
	check_eq(read_back(writer).get_table("merge"), {"a": 1, "b": 2}, "table keeps its keys when a key is added")


func test_writer_set_array() -> void:
	section("TomlWriter.set_array")
	var writer := new_writer()

	# Everything supported
	check_eq(writer.set_array("strings", ["a", "b"]), true, "strings")
	check_eq(writer.set_array("ints", [1, -2, 3]), true, "ints")
	check_eq(writer.set_array("floats", [1.5, 2.0]), true, "floats")
	check_eq(writer.set_array("bools", [true, false]), true, "bools")
	check_eq(writer.set_array("string_names", [&"a", &"b"]), true, "StringNames")
	check_eq(writer.set_array("mixed", [1, 2.5, true, "x"]), true, "mixed types")
	check_eq(writer.set_array("nested", [[1, 2], [3, [4]]]), true, "nested arrays")
	check_eq(writer.set_array("tables", [{"name": "a"}, {"name": "b"}]), true, "array of tables")
	var typed: Array[int] = [7, 8]
	check_eq(writer.set_array("typed", typed), true, "typed array")
	check_eq(writer.set_array("empty", []), true, "empty array")
	check_eq(writer.set_array("deep.deeper.arr", [1]), true, "nested path")

	# Unsupported values are skipped
	check_eq(writer.set_array("partial", [1, Vector2(1, 2), "y", null]), true, "some values unsupported")
	check_eq(writer.set_array("none", [Vector2(), Color(), null]), false, "all values unsupported")
	check_eq(writer.set_array("object", [Node]), false, "object is unsupported")
	check_eq(writer.set_array("packed", [PackedVector2Array([Vector2()]), PackedByteArray([1])]), false, "unsupported packed arrays")
	check_eq(writer.set_array("nested_partial", [[1, Vector2()], 2]), true, "nested array with an unsupported value")
	check_eq(writer.set_array("nested_none", [[Vector2()], 2]), true, "nested array with only unsupported values")
	check_eq(writer.set_array("only_nested_none", [[Vector2()]]), true, "only a nested array with only unsupported values")
	check_eq(writer.set_array("table_partial", [{"a": 1, "v": Vector2()}]), true, "table in array with an unsupported value")

	var reader := read_back(writer)
	check_eq(reader.get_string_arr("strings"), ["a", "b"], "strings round trip")
	check_eq(reader.get_int_arr("ints"), [1, -2, 3], "ints round trip")
	check_eq(reader.get_float_arr("floats"), [1.5, 2.0], "floats round trip, 2.0 stays a float")
	check_eq(reader.get_bool_arr("bools"), [true, false], "bools round trip")
	check_eq(reader.get_string_arr("string_names"), ["a", "b"], "StringNames become strings")
	check_eq(reader.get_array("mixed"), [1, 2.5, true, "x"], "mixed round trip")
	check_eq(reader.get_array("nested"), [[1, 2], [3, [4]]], "nested round trip")
	check_eq(reader.get_array("tables"), [{"name": "a"}, {"name": "b"}], "array of tables round trip")
	check_eq(reader.get_int_arr("typed"), [7, 8], "typed array round trip")
	check_eq(reader.get_int_arr("deep.deeper.arr"), [1], "nested path round trip")
	check_eq(reader.get_array("partial"), [1, "y"], "unsupported values are left out")
	check_eq(reader.exists("none"), false, "all unsupported: nothing is stored")
	check_eq(reader.exists("object"), false, "object: nothing is stored")
	check_eq(reader.exists("packed"), false, "unsupported packed arrays: nothing is stored")
	check_eq(reader.get_array("nested_partial"), [[1], 2], "nested array keeps its supported values")
	check_eq(reader.get_array("nested_none"), [2], "nested array with nothing left is pruned")
	check_eq(reader.exists("only_nested_none"), false, "array left with only empty arrays is pruned")
	check_eq(reader.get_array("table_partial"), [{"a": 1}], "table in array keeps its supported values")

	var unpruned := read_back(writer, false)
	check_eq(unpruned.get_array("empty", [1]), [], "empty array is stored")
	check_eq(unpruned.get_array("nested_none"), [[], 2], "nested array with nothing left is stored empty")


func test_writer_set_table() -> void:
	section("TomlWriter.set_table")
	var writer := new_writer()

	# Everything supported
	check_eq(writer.set_table("values", {
		"s": "text", "sn": &"name", "i": 1, "f": 2.5, "b": true,
		"arr": [1, 2], "tbl": {"x": 1}, "deep": {"a": {"b": {"c": 1}}},
	}), true, "all supported value types")
	check_eq(writer.set_table("keys", {1: "int", 2.5: "float", &"sn": "string name", "with space": "s", "dot.ted": "d"}), true, "all supported key types")
	check_eq(writer.set_table("empty", {}), true, "empty dictionary")
	check_eq(writer.set_table("nested.path", {"a": 1}), true, "nested path")
	var typed: Dictionary[String, int] = {"a": 1}
	check_eq(writer.set_table("typed", typed), true, "typed dictionary")

	# Unsupported keys and values are skipped
	check_eq(writer.set_table("partial", {"a": 1, "v": Vector2(), "n": null}), true, "some values unsupported")
	check_eq(writer.set_table("bad_key", {"a": 1, Vector2(): 2, true: 3, null: 4}), true, "some keys unsupported")
	check_eq(writer.set_table("none", {"v": Vector2(), "c": Color()}), false, "all values unsupported")
	check_eq(writer.set_table("no_keys", {Vector2(): 1, null: 2}), false, "all keys unsupported")
	check_eq(writer.set_table("nested_partial", {"t": {"a": 1, "v": Vector2()}}), true, "nested table with an unsupported value")
	check_eq(writer.set_table("nested_none", {"t": {"v": Vector2()}, "a": 1}), true, "nested table with only unsupported values")
	check_eq(writer.set_table("array_partial", {"arr": [1, Vector2()]}), true, "array in table with an unsupported value")

	# Keys that become the same string: only one is kept
	check_eq(writer.set_table("clash", {1: "int key", "1": "string key"}), true, "keys that clash")

	var reader := read_back(writer)
	check_eq(reader.get_table("values"), {
		"s": "text", "sn": "name", "i": 1, "f": 2.5, "b": true,
		"arr": [1, 2], "tbl": {"x": 1}, "deep": {"a": {"b": {"c": 1}}},
	}, "all value types round trip")
	check_eq(sorted(reader.get_table_keys("keys")), ["1", "2.5", "dot.ted", "sn", "with space"], "keys become strings")
	check_eq(reader.get_int("nested.path.a"), 1, "nested path round trip")
	check_eq(reader.get_table("typed"), {"a": 1}, "typed dictionary round trip")
	check_eq(reader.get_table("partial"), {"a": 1}, "unsupported values are left out")
	check_eq(reader.get_table("bad_key"), {"a": 1}, "unsupported keys are left out")
	check_eq(reader.exists("none"), false, "all values unsupported: nothing is stored")
	check_eq(reader.exists("no_keys"), false, "all keys unsupported: nothing is stored")
	check_eq(reader.get_table("nested_partial"), {"t": {"a": 1}}, "nested table keeps its supported values")
	check_eq(reader.get_table("nested_none"), {"a": 1}, "nested table with nothing left is pruned")
	check_eq(reader.get_table("array_partial"), {"arr": [1]}, "array in table keeps its supported values")
	check_eq(reader.get_table("clash").size(), 1, "keys that clash: one is kept")

	var unpruned := read_back(writer, false)
	check_eq(unpruned.get_table("empty", {"x": 1}), {}, "empty dictionary is stored")
	check_eq(unpruned.get_table("nested_none"), {"t": {}, "a": 1}, "nested table with nothing left is stored empty")


func test_writer_set_table_root() -> void:
	section("TomlWriter.set_table root")
	var writer := new_writer()
	writer.set_int("old", 1)
	writer.set_int("t.old", 2)

	check_eq(writer.set_table("", {"a": 1, "t": {"b": 2}}), true, "empty path replaces the document")
	var reader := read_back(writer)
	check_eq(reader.get_table(""), {"a": 1, "t": {"b": 2}}, "only the new contents are stored")
	check_eq(reader.exists("old"), false, "old top-level values are gone")
	check_eq(reader.exists("t.old"), false, "old nested values are gone")

	check_eq(writer.set_int("c", 3), true, "setters work after replacing the document")
	check_eq(read_back(writer).get_table(""), {"a": 1, "t": {"b": 2}, "c": 3}, "new value is added to the replaced document")

	check_eq(writer.set_table("", {"v": Vector2(), "k": "keep"}), true, "some values unsupported")
	check_eq(read_back(writer).get_table(""), {"k": "keep"}, "unsupported values are left out")

	check_eq(writer.set_table("", {"v": Vector2()}), false, "all values unsupported")
	check_eq(read_back(writer).get_table(""), {"k": "keep"}, "all values unsupported: document is unchanged")

	check_eq(writer.set_table("", {}), true, "empty dictionary")
	check_eq(writer.serialize(false), "", "empty dictionary clears the document")

	# The other setters cannot store a value as the root
	check_eq(writer.set_int("", 1), false, "set_int: empty path")
	check_eq(writer.set_array("", [1]), false, "set_array: empty path")


func test_writer_packed_arrays() -> void:
	section("TomlWriter packed arrays")
	var writer := new_writer()

	var i32 := PackedInt32Array([1, -2, 2147483647, -2147483648])
	var i64 := PackedInt64Array([1, 9223372036854775807, -9223372036854775807 - 1])
	var f32 := PackedFloat32Array([0.5, -2.0, 0.1])
	var f64 := PackedFloat64Array([0.1, 2.5, INF])
	var strs := PackedStringArray(["a", "", "blåbær ✓"])

	# Inside an array
	check_eq(writer.set_array("in_array", [i32, i64, f32, f64, strs]), true, "all supported packed types in an array")
	check_eq(writer.set_array("mixed", [1, PackedInt32Array([2, 3]), "x"]), true, "packed array next to other values")
	check_eq(writer.set_array("empty", [PackedInt32Array()]), true, "empty packed array in an array")

	# Inside a dictionary
	check_eq(writer.set_table("in_table", {"i32": i32, "i64": i64, "f32": f32, "f64": f64, "strs": strs}), true, "all supported packed types in a table")
	check_eq(writer.set_table("deep", {"t": {"p": PackedStringArray(["x"])}}), true, "packed array in a nested table")

	# As the whole value of set_array: Godot converts it to an Array first
	check_eq(writer.set_array("top_i32", i32), true, "PackedInt32Array as the array")
	check_eq(writer.set_array("top_strs", strs), true, "PackedStringArray as the array")

	# Still unsupported
	check_eq(writer.set_array("bytes", [PackedByteArray([1, 2])]), false, "PackedByteArray is unsupported")
	check_eq(writer.set_array("vec2", [PackedVector2Array([Vector2(1, 2)])]), false, "PackedVector2Array is unsupported")
	check_eq(writer.set_array("vec3", [PackedVector3Array([Vector3()])]), false, "PackedVector3Array is unsupported")
	check_eq(writer.set_array("vec4", [PackedVector4Array([Vector4()])]), false, "PackedVector4Array is unsupported")
	check_eq(writer.set_array("colors", [PackedColorArray([Color()])]), false, "PackedColorArray is unsupported")
	check_eq(writer.set_table("partial", {"ok": PackedInt32Array([1]), "bytes": PackedByteArray([1])}), true, "supported and unsupported packed arrays in a table")

	var reader := read_back(writer, false)
	var arr := reader.get_array("in_array")
	check_eq(arr[0], [1, -2, 2147483647, -2147483648], "PackedInt32Array in an array, int32 min and max")
	check_eq(arr[1], [1, 9223372036854775807, -9223372036854775807 - 1], "PackedInt64Array in an array, int64 min and max")
	check_eq(arr[2], [0.5, -2.0, float(f32[2])], "PackedFloat32Array in an array")
	check_eq(arr[3], [0.1, 2.5, INF], "PackedFloat64Array in an array")
	check_eq(arr[4], ["a", "", "blåbær ✓"], "PackedStringArray in an array")
	check_eq(reader.get_array("mixed"), [1, [2, 3], "x"], "packed array next to other values")
	check_eq(reader.get_array("empty"), [[]], "empty packed array is stored empty")
	check_eq(read_back(writer).exists("empty"), false, "empty packed array is pruned")

	check_eq(reader.get_int_arr("in_table.i32"), [1, -2, 2147483647, -2147483648], "PackedInt32Array in a table")
	check_eq(reader.get_int_arr("in_table.i64"), [1, 9223372036854775807, -9223372036854775807 - 1], "PackedInt64Array in a table")
	check_eq(reader.get_float_arr("in_table.f32"), [0.5, -2.0, float(f32[2])], "PackedFloat32Array in a table")
	check_eq(reader.get_float_arr("in_table.f64"), [0.1, 2.5, INF], "PackedFloat64Array in a table")
	check_eq(reader.get_string_arr("in_table.strs"), ["a", "", "blåbær ✓"], "PackedStringArray in a table")
	check_eq(reader.get_string_arr("deep.t.p"), ["x"], "packed array in a nested table")
	check_eq(reader.get_int_arr("top_i32"), [1, -2, 2147483647, -2147483648], "PackedInt32Array as the array")
	check_eq(reader.get_string_arr("top_strs"), ["a", "", "blåbær ✓"], "PackedStringArray as the array")
	check_eq(reader.get_table("partial"), {"ok": [1]}, "unsupported packed array in a table is left out")

	# Float32 values are stored exactly as they are held in memory
	check_eq(reader.get_float("in_table.f32[0]"), 0.5, "float32 0.5 is exact")
	check(reader.get_float("in_table.f32[2]") != 0.1, "float32 0.1 is not exactly 0.1")
	check(is_equal_approx(reader.get_float("in_table.f32[2]"), 0.1), "float32 0.1 is close to 0.1")

	# Converting back to packed arrays gives the original
	check_eq(PackedInt32Array(reader.get_int_arr("in_table.i32")), i32, "PackedInt32Array round trip")
	check_eq(PackedInt64Array(reader.get_int_arr("in_table.i64")), i64, "PackedInt64Array round trip")
	check_eq(PackedFloat32Array(reader.get_float_arr("in_table.f32")), f32, "PackedFloat32Array round trip")
	check_eq(PackedFloat64Array(reader.get_float_arr("in_table.f64")), f64, "PackedFloat64Array round trip")
	check_eq(PackedStringArray(reader.get_string_arr("in_table.strs")), strs, "PackedStringArray round trip")

	var root := new_writer()
	check_eq(root.set_table("", {"p": PackedInt64Array([5])}), true, "packed array in the root table")
	check_eq(read_back(root).get_int_arr("p"), [5], "packed array in the root table round trip")


func test_writer_logging() -> void:
	section("TomlWriter.enable_log")
	# Logging must not change any results.
	for enabled: bool in [true, false]:
		var writer := TomlWriter.new()
		writer.enable_log(enabled and SHOW_LOGS)
		check_eq(writer.set_int("", 1), false, "invalid path (log %s)" % enabled)
		check_eq(writer.set_int("a", 1), true, "valid path (log %s)" % enabled)
		check_eq(writer.set_string("a", "x"), true, "type change (log %s)" % enabled)
		check_eq(writer.set_array("arr", [Vector2()]), false, "nothing serialized (log %s)" % enabled)
		check_eq(writer.set_table("t", {1: 1, "1": 2}), true, "key clash (log %s)" % enabled)


func test_round_trip() -> void:
	section("Round trip: read, write, read")
	var original := new_reader()
	var writer := new_writer()

	check_eq(writer.set_table("table", original.get_table("table")), true, "write a table that was read")
	check_eq(writer.set_array("enemy", original.get_array("enemy")), true, "write an array of tables that was read")
	check_eq(writer.set_array("mixed", original.get_array("arrays.mixed")), true, "write a mixed array that was read")

	var copy := read_back(writer)
	check_eq(copy.get_table("table"), original.get_table("table"), "table survives a round trip")

	var whole := new_writer()
	check_eq(whole.set_table("", original.get_table("")), true, "write a whole document that was read")
	check_eq(read_back(whole, false).get_table(""), original.get_table(""), "whole document survives a round trip without pruning, dates as strings")
	check_eq(copy.get_array("enemy"), original.get_array("enemy"), "array of tables survives a round trip")
	check_eq(copy.get_array("mixed"), original.get_array("arrays.mixed"), "mixed array survives, dates as strings")


# ---------------------------------------------------------------------------
# TomlSerializable
# ---------------------------------------------------------------------------

# A TestPlayer with a value in every variable.
static func full_player() -> TestPlayer:
	var player := TestPlayer.new()
	player.name = "Laverne"
	player.health = 80
	player.speed = 3.5
	player.alive = false
	player.tag = &"villain"
	player.exported = 2.0
	player.weapon = TestWeapon.new()
	player.weapon.name = "Sword"
	player.weapon.damage = 7
	player.offhand.name = "Shield"
	player.offhand.damage = 2
	var potion := TestItem.new()
	potion.name = "Potion"
	potion.count = 3
	var key := TestItem.new()
	key.name = "Key"
	player.inventory = [potion, key]
	player.by_slot = {"belt": potion}
	player.scores = [10, 20]
	player.levels = {1: "one", 2: "two"}
	player.packed = PackedInt32Array([4, 5])
	player.names = PackedStringArray(["a", "b"])
	player.stats = {"strength": 3, "tags": ["x"]}
	player.anything = 1.5
	player.position = Vector2(3, 4)
	player.waypoints = [Vector2(1, 1), Vector2(2, 2)]
	player.color = Color.BLUE
	player.cache = 7
	return player


func test_serializable_write() -> void:
	section("TomlWriter.set_instance")
	var writer := new_writer()

	check_eq(writer.set_instance("player", full_player()), true, "set_instance")
	var reader := read_back(writer, false)

	check_eq(reader.get_string("player.name"), "Laverne", "String")
	check_eq(reader.get_int("player.health"), 80, "int")
	check_eq(reader.get_float("player.speed"), 3.5, "float")
	check_eq(reader.get_bool("player.alive", true), false, "bool")
	check_eq(reader.get_string("player.tag"), "villain", "StringName is stored as a string")
	check_eq(reader.get_float("player.exported"), 2.0, "@export variable")
	check_eq(reader.get_table("player.weapon"), {"name": "Sword", "damage": 7}, "nested object")
	check_eq(reader.get_table("player.offhand"), {"name": "Shield", "damage": 2}, "nested object set in the class")
	check_eq(reader.get_array("player.inventory"), [{"name": "Potion", "count": 3}, {"name": "Key", "count": 1}], "Array of objects")
	check_eq(reader.get_table("player.by_slot"), {"belt": {"name": "Potion", "count": 3}}, "Dictionary of objects")
	check_eq(reader.get_int_arr("player.scores"), [10, 20], "Array[int]")
	check_eq(reader.get_table("player.levels"), {"1": "one", "2": "two"}, "Dictionary[int, String] keys become strings")
	check_eq(reader.get_int_arr("player.packed"), [4, 5], "PackedInt32Array")
	check_eq(reader.get_string_arr("player.names"), ["a", "b"], "PackedStringArray")
	check_eq(reader.get_table("player.stats"), {"strength": 3, "tags": ["x"]}, "untyped Dictionary")
	check_eq(reader.get_float("player.anything"), 1.5, "untyped variable")
	check_eq(reader.get_float_arr("player.position"), [3.0, 4.0], "_to_toml converts Vector2")
	check_eq(reader.get_array("player.waypoints"), [[1.0, 1.0], [2.0, 2.0]], "_to_toml converts Array[Vector2]")
	check_eq(reader.exists("player.color"), false, "unsupported value without a hook is left out")
	check_eq(reader.exists("player.target"), false, "null object is left out")
	check_eq(reader.exists("player.cache"), false, "excluded variable is left out")
	check_eq(reader.exists("player.MAX_HEALTH"), false, "constant is left out")
	check_eq(reader.exists("player.created"), false, "static variable is left out")
	var expected_keys := ["alive", "anything", "by_slot", "exported", "health", "inventory", "levels", "name",
		"names", "offhand", "packed", "position", "scores", "speed", "stats", "tag", "waypoints", "weapon"]
	check_eq(sorted(reader.get_table_keys("player")), expected_keys, "exactly the expected variables are stored")

	# Defaults: null weapon is left out, empty containers are stored empty
	check_eq(writer.set_instance("default", TestPlayer.new()), true, "set_instance with default values")
	var defaults := read_back(writer, false)
	check_eq(defaults.exists("default.weapon"), false, "null nested object is left out")
	check_eq(defaults.get_array("default.inventory", [1]), [], "empty Array of objects is stored empty")

	# Root, inheritance, nested path, overwriting
	var root := new_writer()
	check_eq(root.set_instance("", full_player()), true, "empty path replaces the document")
	check_eq(read_back(root).get_string("name"), "Laverne", "root instance is stored at the top level")
	var boss := TestBoss.new()
	boss.phase = 3
	check_eq(writer.set_instance("boss", boss), true, "inherited class")
	var boss_reader := read_back(writer)
	check_eq(boss_reader.get_int("boss.phase"), 3, "inherited class: own variable")
	check_eq(boss_reader.get_string("boss.name"), "Bernard", "inherited class: parent variable")
	check_eq(boss_reader.exists("boss.cache"), false, "inherited class: parent's excluded variable")
	check_eq(writer.set_instance("a.b.c", TestWeapon.new()), true, "nested path")
	check_eq(writer.set_instance("player", TestWeapon.new()), true, "replaces an existing table")
	check_eq(read_back(writer).get_table("player"), {"name": "", "damage": 1}, "replaced table has only the new object")

	# Inside set_array and set_table
	var sword := TestWeapon.new()
	sword.name = "Sword"
	check_eq(writer.set_array("party", [sword, TestWeapon.new()]), true, "objects in set_array")
	check_eq(read_back(writer).get_array("party"), [{"name": "Sword", "damage": 1}, {"name": "", "damage": 1}], "objects in set_array round trip")
	check_eq(writer.set_table("slots", {"main": sword}), true, "object in set_table")
	check_eq(read_back(writer).get_table("slots.main"), {"name": "Sword", "damage": 1}, "object in set_table round trip")
	check_eq(writer.set_array("plain", [TestPlain.new()]), false, "object that is not a TomlSerializable is skipped")

	# Invalid input
	check_eq(writer.set_instance("nothing", null), false, "null instance")
	check_eq(writer.set_instance("a..b", TestWeapon.new()), false, "invalid path")

	# Reference cycles
	var a := TestCycle.new()
	var b := TestCycle.new()
	a.name = "a"
	b.name = "b"
	a.other = b
	b.other = a
	check_eq(writer.set_instance("cycle", a), true, "reference cycle")
	var cycle := read_back(writer)
	check_eq(cycle.get_string("cycle.other.name"), "b", "cycle: the other object is written")
	check_eq(cycle.exists("cycle.other.other"), false, "cycle: the reference back is left out")
	var self_ref := TestCycle.new()
	self_ref.other = self_ref
	check_eq(writer.set_instance("self", self_ref), true, "object that refers to itself")
	check_eq(read_back(writer, false).get_table("self"), {"name": ""}, "self reference is left out")
	a.other = null # break the cycle so the objects can be freed
	self_ref.other = null


func test_serializable_read() -> void:
	section("TomlReader.get_instance")
	var writer := new_writer()
	writer.set_instance("player", full_player())
	var reader := read_back(writer, false)

	var player: TestPlayer = reader.get_instance("player", TestPlayer)
	check(player != null, "get_instance returns an instance")
	if player == null:
		return
	check(player is TestPlayer, "instance has the requested class")
	check_eq(player.name, "Laverne", "String")
	check_eq(player.health, 80, "int")
	check_eq(player.speed, 3.5, "float")
	check_eq(player.alive, false, "bool")
	check_eq(player.tag, &"villain", "StringName")
	check_eq(player.exported, 2.0, "@export variable")
	check(player.weapon is TestWeapon, "null nested object is created from its class_name")
	check_eq([player.weapon.name, player.weapon.damage], ["Sword", 7], "created nested object is filled")
	check_eq([player.offhand.name, player.offhand.damage], ["Shield", 2], "existing nested object is filled")
	check_eq(player.inventory.size(), 2, "Array of objects")
	check(player.inventory.is_typed() and player.inventory.get_typed_script() == TestItem, "Array of objects stays Array[TestItem]")
	check_eq([player.inventory[0].name, player.inventory[0].count, player.inventory[1].name], ["Potion", 3, "Key"], "Array of objects is filled")
	check(player.by_slot["belt"] is TestItem, "Dictionary of objects")
	check_eq(player.by_slot["belt"].count, 3, "Dictionary of objects is filled")
	check_eq(player.scores, [10, 20], "Array[int]")
	check_eq(player.scores.get_typed_builtin(), TYPE_INT, "Array[int] stays typed")
	check_eq(player.levels, {1: "one", 2: "two"}, "Dictionary[int, String] keys become ints again")
	check_eq(player.packed, PackedInt32Array([4, 5]), "PackedInt32Array")
	check_eq(player.names, PackedStringArray(["a", "b"]), "PackedStringArray")
	check_eq(player.stats, {"strength": 3, "tags": ["x"]}, "untyped Dictionary")
	check_eq(player.anything, 1.5, "untyped variable")
	check_eq(player.position, Vector2(3, 4), "_from_toml converts Vector2")
	check_eq(player.waypoints, [Vector2(1, 1), Vector2(2, 2)], "_from_toml converts Array[Vector2]")
	check_eq(player.color, Color.RED, "skipped variable keeps its default")
	check_eq(player.cache, 42, "excluded variable keeps its default")
	check_eq(player.target, null, "variable missing from the TOML keeps its default")

	# Root, inheritance, other classes
	var root := new_writer()
	root.set_instance("", full_player())
	var root_player: TestPlayer = read_back(root).get_instance("", TestPlayer)
	check_eq(root_player.name if root_player else null, "Laverne", "empty path reads the root table")
	writer.set_instance("boss", TestBoss.new())
	var boss: TestBoss = read_back(writer).get_instance("boss", TestBoss)
	check_eq([boss.phase, boss.name] if boss else null, [1, "Bernard"], "inherited class")
	var enemy: TestEnemy = reader.get_instance("player", TestEnemy)
	check_eq([enemy.name, enemy.damage] if enemy else null, ["Laverne", 5], "a table can be read into another class")

	# Invalid input
	check(TomlReader.new().get_instance("player", TestPlayer) == null, "no document")
	check(reader.get_instance("missing", TestPlayer) == null, "missing path")
	check(reader.get_instance("player.name", TestPlayer) == null, "path to a value, not a table")
	check(reader.get_instance("player", null) == null, "no class")
	check(reader.get_instance("player", TestPlain) == null, "class that is not a TomlSerializable")


func test_serializable_fill() -> void:
	section("TomlReader.fill_instance")
	var reader := new_reader("\n".join([
		'[player]',
		'name = "Filled"',
		'unknown = 1',
		'[partial]',
		'name = "Partial"',
		'health = "not an int"',
		'scores = [1, "two", 3]',
		'[nested_partial.weapon]',
		'name = "Sword"',
		'damage = "x"',
		'[weapon]',
		'name = "Axe"',
		'[mismatch]',
		'weapon = 5',
		'packed = [1, 99999999999]',
		'speed = 5',
	]))

	var player := TestPlayer.new()
	player.health = 55
	check_eq(reader.fill_instance("player", player), true, "fill_instance")
	check_eq(player.name, "Filled", "value from the TOML is set")
	check_eq(player.health, 55, "value missing from the TOML is kept")

	var weapon := TestWeapon.new()
	weapon.damage = 9
	var same := weapon
	check_eq(reader.fill_instance("weapon", weapon), true, "fill a nested-level table")
	check(weapon == same, "the same object is filled, not replaced")
	check_eq([weapon.name, weapon.damage], ["Axe", 9], "layered: kept and new values")

	var partial := TestPlayer.new()
	check_eq(reader.fill_instance("partial", partial), false, "value with the wrong type returns false")
	check_eq(partial.name, "Partial", "other values are still set")
	check_eq(partial.health, 100, "value with the wrong type keeps its default")
	check_eq(partial.scores, [1, 3], "array keeps the elements with the right type")

	var nested := TestPlayer.new()
	check_eq(reader.fill_instance("nested_partial", nested), false, "nested object with a wrong value returns false")
	check_eq(nested.weapon.name if nested.weapon else null, "Sword", "nested object is still created and filled")

	var mismatch := TestPlayer.new()
	check_eq(reader.fill_instance("mismatch", mismatch), false, "values that do not match")
	check_eq(mismatch.weapon, null, "int for an object keeps the default")
	check_eq(mismatch.packed, PackedInt32Array(), "int too large for PackedInt32Array keeps the default")
	check_eq(mismatch.speed, 2.5, "int for a float keeps the default")

	check_eq(reader.fill_instance("", TestEnemy.new()), true, "root table, all keys unknown or tables of the wrong kind")
	check_eq(reader.fill_instance("missing", TestPlayer.new()), false, "missing path")
	check_eq(reader.fill_instance("player", null), false, "null instance")
	check_eq(TomlReader.new().fill_instance("player", TestPlayer.new()), false, "no document")


func test_serializable_round_trip() -> void:
	section("TomlSerializable round trip")
	var original := full_player()
	var writer := new_writer()
	writer.set_instance("", original)
	var copy: TestPlayer = read_back(writer, false).get_instance("", TestPlayer)
	if copy == null:
		fail("round trip", "get_instance returned null")
		return

	for property: Dictionary in original.get_property_list():
		if not (property.usage & PROPERTY_USAGE_SCRIPT_VARIABLE):
			continue
		var name: String = property.name
		if name in ["cache", "color", "target"]:
			continue # excluded, unsupported or null: these keep their defaults
		var before: Variant = original.get(name)
		var after: Variant = copy.get(name)
		if before is TomlSerializable:
			check_eq(inst_to_dict_plain(after), inst_to_dict_plain(before), "%s survives a round trip" % name)
		elif before is Array and not before.is_empty() and before[0] is TomlSerializable:
			check_eq(after.map(inst_to_dict_plain), before.map(inst_to_dict_plain), "%s survives a round trip" % name)
		elif before is Dictionary and name == "by_slot":
			check_eq(inst_to_dict_plain(after["belt"]), inst_to_dict_plain(before["belt"]), "%s survives a round trip" % name)
		else:
			check_eq(after, before, "%s survives a round trip" % name)

	# Writing the copy again gives the same TOML
	var again := new_writer()
	again.set_instance("", copy)
	check_eq(again.serialize(false), writer.serialize(false), "writing the copy gives the same TOML")


# The script variables of an object, for comparing objects in tests.
static func inst_to_dict_plain(object: Variant) -> Variant:
	if not object is Object:
		return object
	var values := {}
	for property: Dictionary in object.get_property_list():
		if property.usage & PROPERTY_USAGE_SCRIPT_VARIABLE:
			values[property.name] = object.get(property.name)
	return values


func test_serializable_nested_hooks() -> void:
	section("TomlSerializable nested hooks")
	var route := TestRoute.new()
	route.position = Vector2(1, 2)
	var start := TestWaypoint.new()
	start.name = "start"
	start.position = Vector3(1, 2, 3)
	var finish := TestWaypoint.new()
	finish.name = "finish"
	finish.position = Vector3(4, 5, 6)
	route.waypoints = [start, finish]
	route.loose = [{"name": "loose", "position": Vector3(7, 8, 9)}]

	var writer := new_writer()
	check_eq(writer.set_instance("route", route), true, "set_instance")
	check_eq(route.hook_calls, [&"position"], "_to_toml only gets the class's own variables")

	var reader := read_back(writer)
	check_eq(reader.get_float_arr("route.position"), [1.0, 2.0], "Vector2 position converted by TestRoute")
	check_eq(reader.get_float_arr("route.waypoints[0].position"), [1.0, 2.0, 3.0], "Vector3 position converted by TestWaypoint")
	check_eq(reader.get_float_arr("route.waypoints[1].position"), [4.0, 5.0, 6.0], "second waypoint converted by TestWaypoint")
	check_eq(reader.get_table("route.loose[0]"), {"name": "loose"}, "Vector3 inside a Dictionary is left out")

	var copy: TestRoute = reader.get_instance("route", TestRoute)
	if copy == null:
		fail("get_instance", "returned null")
		return
	check_eq(copy.hook_calls, [&"position"], "_from_toml only gets the class's own variables")
	check_eq(copy.position, Vector2(1, 2), "Vector2 position read back")
	check_eq(copy.waypoints.size(), 2, "waypoints read back")
	check_eq([copy.waypoints[0].name, copy.waypoints[0].position], ["start", Vector3(1, 2, 3)], "first waypoint read back as Vector3")
	check_eq([copy.waypoints[1].name, copy.waypoints[1].position], ["finish", Vector3(4, 5, 6)], "second waypoint read back as Vector3")
	check_eq(copy.loose, [{"name": "loose"}], "Dictionary is read back without the skipped value")


func test_serializable_logging() -> void:
	section("TomlSerializable logging")
	# Logging must not change any results.
	for enabled: bool in [true, false]:
		var writer := TomlWriter.new()
		writer.enable_log(enabled and SHOW_LOGS)
		check_eq(writer.set_instance("p", full_player()), true, "set_instance with skipped values (log %s)" % enabled)
		var reader := TomlReader.new()
		reader.enable_log(enabled and SHOW_LOGS)
		reader.try_parse('[p]\nname = "x"\nhealth = "y"\nunknown = 1')
		check_eq(reader.fill_instance("p", TestPlayer.new()), false, "fill_instance with problems (log %s)" % enabled)


# ---------------------------------------------------------------------------
# Toml autoload
# ---------------------------------------------------------------------------

func test_toml_parse_file() -> void:
	section("Toml.parse_file")
	var reader := TomlReader.new()
	reader.enable_log(SHOW_LOGS)

	check_eq(Toml.parse_file(reader, ["res://sample.toml"]), OK, "existing file")
	check_eq(reader.get_string("my_name.first"), "Thomas", "file contents are readable")
	check_eq(reader.get_string_arr("general.plugins"), ["this", "that"], "sample.toml: plugins")
	check_eq(reader.get_array("enemy"), [{"name": "Peasant"}, {"name": "Accountant"}], "sample.toml: enemies")

	check_eq(Toml.parse_file(reader, ["res://missing.toml"]), ERR_CANT_OPEN, "missing file")
	check_eq(Toml.parse_file(reader, []), ERR_CANT_OPEN, "no files")
	check_eq(Toml.parse_file(reader, ["res://missing.toml", "res://sample.toml"]), OK, "falls back to the next file")

	var invalid_path := "user://gdtoml_test_invalid.toml"
	var file := FileAccess.open(invalid_path, FileAccess.WRITE)
	file.store_string("this is not toml")
	file.close()
	check_eq(Toml.parse_file(reader, [invalid_path]), ERR_CANT_OPEN, "invalid file")
	check_eq(Toml.parse_file(reader, [invalid_path, "res://sample.toml"]), OK, "invalid file falls back to the next file")
	DirAccess.remove_absolute(invalid_path)

	check_eq(typeof(Toml.enable_logging()), TYPE_BOOL, "enable_logging returns a bool")


func test_toml_vectors() -> void:
	section("Toml vector helpers")
	var f2: Array[float] = [1.5, 2.5]
	var f3: Array[float] = [1.5, 2.5, 3.5]
	var i2: Array[int] = [1, 2]
	var i3: Array[int] = [1, 2, 3]
	var f_wrong: Array[float] = [1.0]
	var i_wrong: Array[int] = [1, 2, 3, 4]

	check_eq(Toml.to_vec2(f2), Vector2(1.5, 2.5), "to_vec2")
	check_eq(Toml.to_vec2(f_wrong), Vector2.ZERO, "to_vec2 wrong size")
	check_eq(Toml.from_vec2(Vector2(1.5, 2.5)), [1.5, 2.5], "from_vec2")
	check_eq(Toml.to_vec2i(i2), Vector2i(1, 2), "to_vec2i")
	check_eq(Toml.to_vec2i(i_wrong), Vector2i.ZERO, "to_vec2i wrong size")
	check_eq(Toml.from_vec2i(Vector2i(1, 2)), [1, 2], "from_vec2i")
	check_eq(Toml.to_vec3(f3), Vector3(1.5, 2.5, 3.5), "to_vec3")
	check_eq(Toml.to_vec3(f2), Vector3.ZERO, "to_vec3 wrong size")
	check_eq(Toml.from_vec3(Vector3(1.5, 2.5, 3.5)), [1.5, 2.5, 3.5], "from_vec3")
	check_eq(Toml.to_vec3i(i3), Vector3i(1, 2, 3), "to_vec3i")
	check_eq(Toml.to_vec3i(i2), Vector3i.ZERO, "to_vec3i wrong size")
	check_eq(Toml.from_vec3i(Vector3i(1, 2, 3)), [1, 2, 3], "from_vec3i")

	# Store vectors with the writer and read them back
	var writer := new_writer()
	writer.set_array("pos", Toml.from_vec2(Vector2(1.5, 2.0)))
	writer.set_array("cell", Toml.from_vec2i(Vector2i(3, 4)))
	writer.set_array("scale", Toml.from_vec3(Vector3(1.0, 2.0, 3.0)))
	writer.set_array("chunk", Toml.from_vec3i(Vector3i(5, 6, 7)))
	var reader := read_back(writer)
	check_eq(Toml.to_vec2(reader.get_float_arr("pos")), Vector2(1.5, 2.0), "Vector2 round trip")
	check_eq(Toml.to_vec2i(reader.get_int_arr("cell")), Vector2i(3, 4), "Vector2i round trip")
	check_eq(Toml.to_vec3(reader.get_float_arr("scale")), Vector3(1.0, 2.0, 3.0), "Vector3 round trip")
	check_eq(Toml.to_vec3i(reader.get_int_arr("chunk")), Vector3i(5, 6, 7), "Vector3i round trip")


# ---------------------------------------------------------------------------
# Test helpers
# ---------------------------------------------------------------------------

func section(name: String) -> void:
	_end_section()
	_section = name
	_section_passed = 0
	_section_failed = 0


func _end_section() -> void:
	if _section.is_empty():
		return
	var status := "ok" if _section_failed == 0 else "FAILED"
	print("%-40s %3d passed, %d failed  %s" % [_section, _section_passed, _section_failed, status])
	_section = ""


func check(condition: bool, description: String) -> void:
	if condition:
		_pass()
	else:
		fail(description, "condition was false")


# Compares values and types, so 1 and 1.0 are not equal, and checks
# arrays and dictionaries element by element.
func check_eq(actual: Variant, expected: Variant, description: String) -> void:
	if deep_equal(actual, expected):
		_pass()
	else:
		fail(description, "expected %s (%s), got %s (%s)" % [
			var_to_str(expected), type_string(typeof(expected)),
			var_to_str(actual), type_string(typeof(actual)),
		])


func fail(description: String, details: String) -> void:
	_failed += 1
	_section_failed += 1
	printerr("FAIL [%s] %s: %s" % [_section, description, details])


func _pass() -> void:
	_passed += 1
	_section_passed += 1


static func deep_equal(a: Variant, b: Variant) -> bool:
	if typeof(a) != typeof(b):
		return false

	if a is float and is_nan(a) and is_nan(b):
		return true

	if a is Array:
		if a.size() != b.size():
			return false
		for i: int in a.size():
			if not deep_equal(a[i], b[i]):
				return false
		return true

	if a is Dictionary:
		if a.size() != b.size():
			return false
		for key: Variant in a:
			if not b.has(key) or not deep_equal(a[key], b[key]):
				return false
		return true

	return a == b


static func sorted(arr: Array) -> Array:
	var copy := arr.duplicate()
	copy.sort()
	return copy
