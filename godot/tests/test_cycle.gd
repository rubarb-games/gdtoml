# Two of these can refer to each other, to test reference cycles.
class_name TestCycle
extends TomlSerializable

var name := ""
var other: TestCycle
