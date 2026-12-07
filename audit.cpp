#include <algorithm>
#include <array>
#include <charconv>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using number = long long;
using fields = std::vector<std::string>;
struct Rule { number divisor, dimension_step, bill_step, minimum; };
struct Shipment { std::string id, service; std::array<number,3> dimensions; number actual, billed; };

bool key_char(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.';
}
std::string key(const std::string& s) {
    if (s.empty() || s.size() > 80 || !std::all_of(s.begin(), s.end(), key_char))
        throw std::runtime_error("invalid identifier");
    // Safe as plain text and not a spreadsheet formula when exported.
    if (s.front() == '-') throw std::runtime_error("identifier cannot start with hyphen");
    return s;
}
number parse(const std::string& s, number low, number high) {
    number n = 0;
    auto result = std::from_chars(s.data(), s.data() + s.size(), n);
    if (result.ec != std::errc{} || result.ptr != s.data() + s.size() || n < low || n > high)
        throw std::runtime_error("invalid integer, expected " + std::to_string(low) + ".." + std::to_string(high));
    return n;
}
fields split(const std::string& line) {
    std::stringstream stream(line);
    std::string value;
    fields parts;
    while (std::getline(stream, value, ',')) parts.push_back(value);
    if (!line.empty() && line.back() == ',') parts.emplace_back();
    return parts;
}
template<class Handler>
void read_table(const char* path, const std::string& header, std::size_t width, Handler handler) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error(std::string("cannot open ") + path);
    std::string line;
    auto normalize = [&] { if (!line.empty() && line.back() == '\r') line.pop_back(); };
    if (!std::getline(input, line)) throw std::runtime_error(std::string(path) + ": missing header");
    normalize();
    if (line != header) throw std::runtime_error(std::string(path) + ": unexpected header");
    std::size_t count = 1;
    while (std::getline(input, line)) {
        ++count;
        normalize();
        try {
            if (line.size() > 1024) throw std::runtime_error("row exceeds 1024 bytes");
            fields row = split(line);
            if (row.size() != width) throw std::runtime_error("incorrect column count");
            handler(row);
        } catch (const std::exception& e) {
            throw std::runtime_error(std::string(path) + ":" + std::to_string(count) + ": " + e.what());
        }
    }
    if (input.bad()) throw std::runtime_error(std::string(path) + ": read failed");
    if (count == 1) throw std::runtime_error(std::string(path) + ": no data rows");
}
number ceil_div(number a, number b) { return a / b + (a % b != 0); }
number round_up(number a, number b) { return ceil_div(a,b) * b; }

int main(int argc, char** argv) {
    try {
        if (argc != 3) throw std::runtime_error("usage: dimensional-weight-check RULES.csv SHIPMENTS.csv");
        std::map<std::string,Rule> rules;
        read_table(argv[1],"service,divisor_cm3_per_kg,dimension_step_mm,bill_step_g,minimum_g",5,[&](const fields& row) {
            Rule r{parse(row[1],1,100000),parse(row[2],1,10000),parse(row[3],1,1000000),parse(row[4],0,1000000000)};
            if (!rules.emplace(key(row[0]),r).second) throw std::runtime_error("duplicate service");
        });
        std::set<std::string> ids;
        std::vector<Shipment> rows;
        read_table(argv[2],"id,service,length_mm,width_mm,height_mm,actual_g,billed_g",7,[&](const fields& row) {
            Shipment s{key(row[0]),key(row[1]),{parse(row[2],1,100000),parse(row[3],1,100000),parse(row[4],1,100000)},parse(row[5],1,1000000000),parse(row[6],0,1000000000)};
            if (!ids.insert(s.id).second) throw std::runtime_error("duplicate shipment");
            if (rules.find(s.service) == rules.end()) throw std::runtime_error("unknown service");
            rows.push_back(s);
        });
        bool mismatch = false;
        std::cout << "id,service,rounded_length_mm,rounded_width_mm,rounded_height_mm,volume_mm3,dim_g_ceil,actual_g,minimum_g,basis,estimated_g,billed_g,delta_g,result\n";
        for (auto s : rows) {
            const auto& r = rules.at(s.service);
            auto& d = s.dimensions;
            for (auto& x : d) x = round_up(x,r.dimension_step);
            // At most three factors of 110000 each; fits in signed 64-bit.
            number v = d[0] * d[1] * d[2];
            number dim = ceil_div(v, r.divisor);
            number base = std::max({s.actual,dim,r.minimum});
            number expected = round_up(base, r.bill_step);
            number delta = s.billed - expected;
            std::string basis;
            if (base == s.actual) basis += "actual+";
            if (base == dim) basis += "dimensional+";
            if (base == r.minimum) basis += "minimum+";
            basis.pop_back();
            mismatch = mismatch || delta != 0;
            std::cout << s.id << ',' << s.service << ',' << d[0] << ',' << d[1] << ',' << d[2] << ',' << v
                      << ',' << dim << ',' << s.actual << ',' << r.minimum << ',' << basis
                      << ',' << expected << ',' << s.billed << ',' << delta << ','
                      << (delta == 0 ? "match" : delta > 0 ? "above" : "below") << '\n';
        }
        if (!std::cout.flush()) return 2;
        return mismatch ? 1 : 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 2;
    }
}
