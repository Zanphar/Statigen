// Ordered, dynamically typed value used for config, front matter and templates.
#pragma once

#include <cmath>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace sg {

class Value {
public:
    enum class Type { Null, Bool, Int, Double, String, Array, Object };

    Value() = default;
    Value(std::nullptr_t) {}
    Value(bool b) : type_(Type::Bool), bool_(b) {}
    Value(int v) : type_(Type::Int), int_(v) {}
    Value(long long v) : type_(Type::Int), int_(v) {}
    Value(unsigned v) : type_(Type::Int), int_(static_cast<long long>(v)) {}
    Value(size_t v) : type_(Type::Int), int_(static_cast<long long>(v)) {}
    Value(double v) : type_(Type::Double), dbl_(v) {}
    Value(const char* s) : type_(Type::String), str_(s ? s : "") {}
    Value(std::string s) : type_(Type::String), str_(std::move(s)) {}
    Value(std::string_view s) : type_(Type::String), str_(s) {}

    static Value array() {
        Value v;
        v.type_ = Type::Array;
        return v;
    }
    static Value object() {
        Value v;
        v.type_ = Type::Object;
        return v;
    }
    static Value num(double d) {
        Value v;
        v.type_ = Type::Double;
        v.dbl_ = d;
        return v;
    }

    Type type() const { return type_; }
    bool isNull() const { return type_ == Type::Null; }
    bool isArray() const { return type_ == Type::Array; }
    bool isObject() const { return type_ == Type::Object; }
    bool isString() const { return type_ == Type::String; }
    bool isNumber() const { return type_ == Type::Int || type_ == Type::Double; }

    bool truthy() const {
        switch (type_) {
            case Type::Null: return false;
            case Type::Bool: return bool_;
            case Type::Int: return int_ != 0;
            case Type::Double: return dbl_ != 0.0;
            case Type::String: return !str_.empty();
            case Type::Array: return !arr_.empty();
            case Type::Object: return !obj_.empty();
        }
        return false;
    }

    std::string str() const {
        switch (type_) {
            case Type::Null: return "";
            case Type::Bool: return bool_ ? "true" : "false";
            case Type::Int: return std::to_string(int_);
            case Type::Double: {
                std::string s = std::to_string(dbl_);
                if (s.find('.') != std::string::npos) {
                    while (!s.empty() && s.back() == '0') s.pop_back();
                    if (!s.empty() && s.back() == '.') s.pop_back();
                }
                return s;
            }
            case Type::String: return str_;
            case Type::Array: {
                std::string s;
                for (size_t i = 0; i < arr_.size(); ++i) {
                    if (i) s += ", ";
                    s += arr_[i].str();
                }
                return s;
            }
            case Type::Object: return "[object]";
        }
        return "";
    }

    long long integer() const {
        if (type_ == Type::Int) return int_;
        if (type_ == Type::Double) return static_cast<long long>(dbl_);
        if (type_ == Type::Bool) return bool_ ? 1 : 0;
        if (type_ == Type::String) return std::atoll(str_.c_str());
        return 0;
    }
    double real() const {
        if (type_ == Type::Double) return dbl_;
        if (type_ == Type::Int) return static_cast<double>(int_);
        if (type_ == Type::String) return std::atof(str_.c_str());
        if (type_ == Type::Bool) return bool_ ? 1 : 0;
        return 0;
    }
    bool boolean() const { return truthy(); }

    size_t size() const {
        if (type_ == Type::Array) return arr_.size();
        if (type_ == Type::Object) return obj_.size();
        if (type_ == Type::String) return str_.size();
        return 0;
    }
    bool empty() const { return size() == 0; }

    const std::vector<Value>& items() const { return arr_; }
    std::vector<Value>& items() { return arr_; }
    const std::vector<std::pair<std::string, Value>>& entries() const { return obj_; }

    void push(Value v) {
        if (type_ != Type::Array) {
            type_ = Type::Array;
            arr_.clear();
        }
        arr_.push_back(std::move(v));
    }

    void set(const std::string& key, Value v) {
        if (type_ != Type::Object) {
            type_ = Type::Object;
            obj_.clear();
        }
        for (auto& kv : obj_) {
            if (kv.first == key) {
                kv.second = std::move(v);
                return;
            }
        }
        obj_.emplace_back(key, std::move(v));
    }

    bool has(const std::string& key) const { return get(key) != nullptr; }

    const Value* get(const std::string& key) const {
        if (type_ != Type::Object) return nullptr;
        for (const auto& kv : obj_)
            if (kv.first == key) return &kv.second;
        return nullptr;
    }

    Value* get(const std::string& key) {
        if (type_ != Type::Object) return nullptr;
        for (auto& kv : obj_)
            if (kv.first == key) return &kv.second;
        return nullptr;
    }

    const Value& getOr(const std::string& key, const Value& fallback) const {
        const Value* v = get(key);
        return v ? *v : fallback;
    }

    std::string getString(const std::string& key, const std::string& fallback = "") const {
        const Value* v = get(key);
        return (v && !v->isNull()) ? v->str() : fallback;
    }

    bool getBool(const std::string& key, bool fallback = false) const {
        const Value* v = get(key);
        return v ? v->truthy() : fallback;
    }

    long long getInt(const std::string& key, long long fallback = 0) const {
        const Value* v = get(key);
        return v ? v->integer() : fallback;
    }

    const Value* at(size_t index) const {
        if (type_ != Type::Array || index >= arr_.size()) return nullptr;
        return &arr_[index];
    }

    // Flatten object entries into "a.b" style lookups.
    const Value* path(const std::string& dotted) const {
        const Value* cur = this;
        size_t start = 0;
        while (start <= dotted.size()) {
            const size_t dot = dotted.find('.', start);
            const std::string part = dotted.substr(start, dot == std::string::npos ? std::string::npos : dot - start);
            if (!part.empty()) {
                cur = cur->get(part);
                if (!cur) return nullptr;
            }
            if (dot == std::string::npos) break;
            start = dot + 1;
        }
        return cur;
    }

    void mergeFrom(const Value& other) {
        if (other.type_ != Type::Object) return;
        for (const auto& kv : other.obj_) set(kv.first, kv.second);
    }

private:
    Type type_ = Type::Null;
    bool bool_ = false;
    long long int_ = 0;
    double dbl_ = 0.0;
    std::string str_;
    std::vector<Value> arr_;
    std::vector<std::pair<std::string, Value>> obj_;
};

}  // namespace sg
