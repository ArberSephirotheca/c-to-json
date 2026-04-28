#pragma once
#include <string>
#include <vector>

namespace boost {

struct token_compress_t { int v; };
const token_compress_t token_compress_on = {1};
const token_compress_t token_compress_off = {0};

template <class Pred> struct is_any_of_t {
    Pred p;
};
template <class CharT> is_any_of_t<const CharT*> is_any_of(const CharT* s);

template <class Sequence, class Range, class Pred>
void split(Sequence& s, const Range& r, Pred p, token_compress_t = token_compress_off);

void to_lower(std::string&);
void to_upper(std::string&);
void trim(std::string&);
void trim_left(std::string&);
void trim_right(std::string&);
bool starts_with(const std::string&, const std::string&);
bool ends_with(const std::string&, const std::string&);
bool iequals(const std::string&, const std::string&);
std::string replace_all_copy(const std::string&, const std::string&, const std::string&);

} // namespace boost
