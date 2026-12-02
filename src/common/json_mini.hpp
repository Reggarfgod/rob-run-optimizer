#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace json_mini {

enum class Type { Null, Bool, Number, String, Array, Object };

struct Value {
    Type type = Type::Null;
    bool bool_val = false;
    double num_val = 0.0;
    bool is_int = false;
    int64_t int_val = 0;
    std::string str_val;
    std::vector<Value> arr_val;
    std::vector<std::pair<std::string, Value>> obj_val; // preserves insertion order

    static Value make_null();
    static Value make_bool(bool b);
    static Value make_int(int64_t n);
    static Value make_double(double d);
    static Value make_string(std::string s);
    static Value make_array();
    static Value make_object();

    bool has(const std::string& key) const;
    const Value* get(const std::string& key) const;
    Value* get_mut(const std::string& key);
    void set(const std::string& key, Value val);
};

Value parse(const std::string& s);
std::string dump(const Value& v, bool pretty = false);

} // namespace json_mini
