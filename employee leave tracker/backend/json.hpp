#ifndef JSON_HPP
#define JSON_HPP

#include <string>
#include <vector>
#include <map>
#include <sstream>
#include <iostream>
#include <iomanip>
#include <cctype>

namespace nlohmann {

class json {
public:
    enum Type { TYPE_NULL, TYPE_BOOL, TYPE_NUMBER, TYPE_STRING, TYPE_ARRAY, TYPE_OBJECT };

private:
    Type type_;
    bool bool_val_;
    double num_val_;
    std::string str_val_;
    std::vector<json> arr_val_;
    std::map<std::string, json> obj_val_;

public:
    json() : type_(TYPE_NULL), bool_val_(false), num_val_(0.0) {}
    json(std::nullptr_t) : type_(TYPE_NULL), bool_val_(false), num_val_(0.0) {}
    json(bool b) : type_(TYPE_BOOL), bool_val_(b), num_val_(0.0) {}
    json(int n) : type_(TYPE_NUMBER), bool_val_(false), num_val_(n) {}
    json(unsigned int n) : type_(TYPE_NUMBER), bool_val_(false), num_val_(n) {}
    json(long n) : type_(TYPE_NUMBER), bool_val_(false), num_val_(n) {}
    json(unsigned long n) : type_(TYPE_NUMBER), bool_val_(false), num_val_(static_cast<double>(n)) {}
    json(long long n) : type_(TYPE_NUMBER), bool_val_(false), num_val_(static_cast<double>(n)) {}
    json(unsigned long long n) : type_(TYPE_NUMBER), bool_val_(false), num_val_(static_cast<double>(n)) {}
    json(double n) : type_(TYPE_NUMBER), bool_val_(false), num_val_(n) {}
    json(const char* s) : type_(TYPE_STRING), bool_val_(false), num_val_(0.0), str_val_(s ? s : "") {}
    json(const std::string& s) : type_(TYPE_STRING), bool_val_(false), num_val_(0.0), str_val_(s) {}

    static json array() {
        json j;
        j.type_ = TYPE_ARRAY;
        return j;
    }

    static json object() {
        json j;
        j.type_ = TYPE_OBJECT;
        return j;
    }

    Type type() const { return type_; }
    bool is_null() const { return type_ == TYPE_NULL; }
    bool is_boolean() const { return type_ == TYPE_BOOL; }
    bool is_number() const { return type_ == TYPE_NUMBER; }
    bool is_string() const { return type_ == TYPE_STRING; }
    bool is_array() const { return type_ == TYPE_ARRAY; }
    bool is_object() const { return type_ == TYPE_OBJECT; }

    bool contains(const std::string& key) const {
        if (type_ != TYPE_OBJECT) return false;
        return obj_val_.find(key) != obj_val_.end();
    }

    template<typename T>
    T value(const std::string& key, const T& default_val) const;

    std::string value(const std::string& key, const char* default_val) const;

    json& operator[](const std::string& key) {
        if (type_ != TYPE_OBJECT) {
            type_ = TYPE_OBJECT;
            obj_val_.clear();
        }
        return obj_val_[key];
    }

    const json& operator[](const std::string& key) const {
        static json null_json;
        if (type_ != TYPE_OBJECT) return null_json;
        auto it = obj_val_.find(key);
        if (it != obj_val_.end()) return it->second;
        return null_json;
    }

    json& operator[](size_t index) {
        if (type_ != TYPE_ARRAY) {
            type_ = TYPE_ARRAY;
            arr_val_.clear();
        }
        if (index >= arr_val_.size()) {
            arr_val_.resize(index + 1);
        }
        return arr_val_[index];
    }

    const json& operator[](size_t index) const {
        static json null_json;
        if (type_ != TYPE_ARRAY || index >= arr_val_.size()) return null_json;
        return arr_val_[index];
    }

    void push_back(const json& val) {
        if (type_ != TYPE_ARRAY) {
            type_ = TYPE_ARRAY;
            arr_val_.clear();
        }
        arr_val_.push_back(val);
    }

    size_t size() const {
        if (type_ == TYPE_ARRAY) return arr_val_.size();
        if (type_ == TYPE_OBJECT) return obj_val_.size();
        return 0;
    }

    bool empty() const { return size() == 0; }

    template<typename T>
    T get() const;

    std::string dump(int indent = -1) const {
        std::ostringstream ss;
        serialize(ss, indent, 0);
        return ss.str();
    }

    static json parse(const std::string& s) {
        size_t idx = 0;
        skip_ws(s, idx);
        return parse_value(s, idx);
    }

private:
    static void skip_ws(const std::string& s, size_t& idx) {
        while (idx < s.size() && (s[idx] == ' ' || s[idx] == '\t' || s[idx] == '\n' || s[idx] == '\r')) {
            idx++;
        }
    }

    static json parse_value(const std::string& s, size_t& idx) {
        skip_ws(s, idx);
        if (idx >= s.size()) return json();

        char c = s[idx];
        if (c == 'n') {
            if (s.substr(idx, 4) == "null") { idx += 4; return json(); }
        } else if (c == 't') {
            if (s.substr(idx, 4) == "true") { idx += 4; return json(true); }
        } else if (c == 'f') {
            if (s.substr(idx, 5) == "false") { idx += 5; return json(false); }
        } else if (c == '"') {
            return json(parse_string(s, idx));
        } else if (c == '[') {
            return parse_array(s, idx);
        } else if (c == '{') {
            return parse_object(s, idx);
        } else if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
            return parse_number(s, idx);
        }
        return json();
    }

    static std::string parse_string(const std::string& s, size_t& idx) {
        idx++; // skip opening quote
        std::string res;
        while (idx < s.size()) {
            char c = s[idx++];
            if (c == '"') break;
            if (c == '\\' && idx < s.size()) {
                char esc = s[idx++];
                if (esc == '"') res += '"';
                else if (esc == '\\') res += '\\';
                else if (esc == '/') res += '/';
                else if (esc == 'b') res += '\b';
                else if (esc == 'f') res += '\f';
                else if (esc == 'n') res += '\n';
                else if (esc == 'r') res += '\r';
                else if (esc == 't') res += '\t';
                else if (esc == 'u' && idx + 4 <= s.size()) {
                    idx += 4;
                    res += '?';
                }
            } else {
                res += c;
            }
        }
        return res;
    }

    static json parse_number(const std::string& s, size_t& idx) {
        size_t start = idx;
        if (s[idx] == '-') idx++;
        while (idx < s.size() && std::isdigit(static_cast<unsigned char>(s[idx]))) idx++;
        bool is_float = false;
        if (idx < s.size() && s[idx] == '.') {
            is_float = true;
            idx++;
            while (idx < s.size() && std::isdigit(static_cast<unsigned char>(s[idx]))) idx++;
        }
        if (idx < s.size() && (s[idx] == 'e' || s[idx] == 'E')) {
            is_float = true;
            idx++;
            if (idx < s.size() && (s[idx] == '+' || s[idx] == '-')) idx++;
            while (idx < s.size() && std::isdigit(static_cast<unsigned char>(s[idx]))) idx++;
        }
        std::string num_str = s.substr(start, idx - start);
        double val = std::stod(num_str);
        if (!is_float && val == static_cast<long long>(val)) {
            return json(static_cast<long long>(val));
        }
        return json(val);
    }

    static json parse_array(const std::string& s, size_t& idx) {
        idx++; // skip '['
        json res = json::array();
        skip_ws(s, idx);
        if (idx < s.size() && s[idx] == ']') {
            idx++;
            return res;
        }

        while (idx < s.size()) {
            res.push_back(parse_value(s, idx));
            skip_ws(s, idx);
            if (idx < s.size() && s[idx] == ',') {
                idx++;
                skip_ws(s, idx);
            } else if (idx < s.size() && s[idx] == ']') {
                idx++;
                break;
            } else {
                break;
            }
        }
        return res;
    }

    static json parse_object(const std::string& s, size_t& idx) {
        idx++; // skip '{'
        json res = json::object();
        skip_ws(s, idx);
        if (idx < s.size() && s[idx] == '}') {
            idx++;
            return res;
        }

        while (idx < s.size()) {
            skip_ws(s, idx);
            if (idx >= s.size() || s[idx] != '"') break;
            std::string key = parse_string(s, idx);
            skip_ws(s, idx);
            if (idx < s.size() && s[idx] == ':') {
                idx++;
            } else {
                break;
            }
            res[key] = parse_value(s, idx);
            skip_ws(s, idx);
            if (idx < s.size() && s[idx] == ',') {
                idx++;
                skip_ws(s, idx);
            } else if (idx < s.size() && s[idx] == '}') {
                idx++;
                break;
            } else {
                break;
            }
        }
        return res;
    }

    void serialize(std::ostream& os, int indent, int current_indent) const {
        std::string ind_str = (indent > 0) ? std::string(current_indent * indent, ' ') : "";
        std::string next_ind_str = (indent > 0) ? std::string((current_indent + 1) * indent, ' ') : "";
        std::string nl = (indent > 0) ? "\n" : "";
        std::string sp = (indent > 0) ? " " : "";

        switch (type_) {
            case TYPE_NULL: os << "null"; break;
            case TYPE_BOOL: os << (bool_val_ ? "true" : "false"); break;
            case TYPE_NUMBER:
                if (num_val_ == static_cast<long long>(num_val_)) {
                    os << static_cast<long long>(num_val_);
                } else {
                    os << num_val_;
                }
                break;
            case TYPE_STRING: {
                os << '"';
                for (char c : str_val_) {
                    if (c == '"') os << "\\\"";
                    else if (c == '\\') os << "\\\\";
                    else if (c == '\b') os << "\\b";
                    else if (c == '\f') os << "\\f";
                    else if (c == '\n') os << "\\n";
                    else if (c == '\r') os << "\\r";
                    else if (c == '\t') os << "\\t";
                    else os << c;
                }
                os << '"';
                break;
            }
            case TYPE_ARRAY: {
                if (arr_val_.empty()) {
                    os << "[]";
                    break;
                }
                os << "[" << nl;
                for (size_t i = 0; i < arr_val_.size(); ++i) {
                    os << next_ind_str;
                    arr_val_[i].serialize(os, indent, current_indent + 1);
                    if (i + 1 < arr_val_.size()) os << ",";
                    os << nl;
                }
                os << ind_str << "]";
                break;
            }
            case TYPE_OBJECT: {
                if (obj_val_.empty()) {
                    os << "{}";
                    break;
                }
                os << "{" << nl;
                size_t count = 0;
                for (auto it = obj_val_.begin(); it != obj_val_.end(); ++it, ++count) {
                    os << next_ind_str << '"' << it->first << "\":" << sp;
                    it->second.serialize(os, indent, current_indent + 1);
                    if (count + 1 < obj_val_.size()) os << ",";
                    os << nl;
                }
                os << ind_str << "}";
                break;
            }
        }
    }
};

template<>
inline std::string json::get<std::string>() const {
    if (type_ == TYPE_STRING) return str_val_;
    if (type_ == TYPE_NUMBER) {
        if (num_val_ == static_cast<long long>(num_val_)) return std::to_string(static_cast<long long>(num_val_));
        return std::to_string(num_val_);
    }
    if (type_ == TYPE_BOOL) return bool_val_ ? "true" : "false";
    return "";
}

template<>
inline int json::get<int>() const {
    if (type_ == TYPE_NUMBER) return static_cast<int>(num_val_);
    if (type_ == TYPE_STRING) {
        try { return std::stoi(str_val_); } catch (...) { return 0; }
    }
    return 0;
}

template<>
inline long long json::get<long long>() const {
    if (type_ == TYPE_NUMBER) return static_cast<long long>(num_val_);
    if (type_ == TYPE_STRING) {
        try { return std::stoll(str_val_); } catch (...) { return 0; }
    }
    return 0;
}

template<>
inline double json::get<double>() const {
    if (type_ == TYPE_NUMBER) return num_val_;
    if (type_ == TYPE_STRING) {
        try { return std::stod(str_val_); } catch (...) { return 0.0; }
    }
    return 0.0;
}

template<>
inline bool json::get<bool>() const {
    if (type_ == TYPE_BOOL) return bool_val_;
    if (type_ == TYPE_NUMBER) return num_val_ != 0;
    if (type_ == TYPE_STRING) return str_val_ == "true" || str_val_ == "1";
    return false;
}

template<typename T>
inline T json::value(const std::string& key, const T& default_val) const {
    if (!contains(key)) return default_val;
    return (*this)[key].get<T>();
}

inline std::string json::value(const std::string& key, const char* default_val) const {
    if (!contains(key)) return std::string(default_val);
    return (*this)[key].get<std::string>();
}

} // namespace nlohmann

#endif // JSON_HPP
