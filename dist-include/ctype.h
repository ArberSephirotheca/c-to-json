#pragma once

int isalnum(int c);
int isalpha(int c);
int isdigit(int c);
int isspace(int c);
int isupper(int c);
int islower(int c);
int ispunct(int c);
int isxdigit(int c);
int iscntrl(int c);
int isprint(int c);
int isgraph(int c);
int toupper(int c);
int tolower(int c);

// Also expose in std:: -- some TUs use std::tolower/std::isX while only <ctype.h>
// is transitively included (not <cctype>). Harmless for the AST tooling.
namespace std {
  using ::isalnum; using ::isalpha; using ::isdigit; using ::isspace;
  using ::isupper; using ::islower; using ::ispunct; using ::isxdigit;
  using ::iscntrl; using ::isprint; using ::isgraph;
  using ::toupper; using ::tolower;
}
