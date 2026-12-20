#include "services/airport_search.h"

#include <cctype>

namespace services::airport_search {

namespace {

char lower(char c) {
  return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
}

/** True when `text` begins with the `len` chars of `word`, ignoring case. */
bool startsWithIgnoreCase(const char* text, const char* word, size_t len) {
  for (size_t i = 0; i < len; ++i) {
    if (text[i] == '\0' || lower(text[i]) != lower(word[i])) {
      return false;
    }
  }
  return true;
}

/** True when the `len` chars of `word` occur anywhere in `text`. */
bool containsIgnoreCase(const char* text, const char* word, size_t len) {
  for (; *text != '\0'; ++text) {
    if (startsWithIgnoreCase(text, word, len)) {
      return true;
    }
  }
  return false;
}

bool wordFound(const char* ident, const char* name, const char* word,
               size_t len) {
  return containsIgnoreCase(ident, word, len) ||
         containsIgnoreCase(name, word, len);
}

const char* skipSpaces(const char* p) {
  while (*p == ' ') {
    ++p;
  }
  return p;
}

size_t wordLength(const char* p) {
  size_t len = 0;
  while (p[len] != '\0' && p[len] != ' ') {
    ++len;
  }
  return len;
}

}  // namespace

bool matches(const char* ident, const char* name, const char* query) {
  const char* word = skipSpaces(query);
  while (*word != '\0') {
    const size_t len = wordLength(word);
    if (!wordFound(ident, name, word, len)) {
      return false;
    }
    word = skipSpaces(word + len);
  }
  return true;
}

}  // namespace services::airport_search
