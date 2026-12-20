#include "services/airport_search.h"

#include <cctype>
#include <cstdint>
#include <cstring>

namespace services::airport_search {

namespace {

/** Room for the longest ident or name (data::large_airports uses 5 / 27). */
constexpr size_t kMaxFoldedLen = 32;

bool isAlnum(char c) { return std::isalnum(static_cast<unsigned char>(c)); }

char lower(char c) {
  return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
}

/**
 * Copy the first `len` chars of `src` (or up to its NUL) into `out` in
 * lowercase, keeping letters, digits and spaces and dropping punctuation:
 * "Chicago O'Hare" -> "chicago ohare", "Leipzig/Halle" -> "leipzighalle".
 * Spaces stay so a word can't match across two ("sea" doesn't find "Boise
 * Air"). Stops at `out_size` - 1 chars.
 */
void fold(const char* src, size_t len, char* out, size_t out_size) {
  size_t n = 0;
  for (size_t i = 0; i < len && src[i] != '\0' && n + 1 < out_size; ++i) {
    if (isAlnum(src[i]) || src[i] == ' ') {
      out[n++] = lower(src[i]);
    }
  }
  out[n] = '\0';
}

/** Query words are runs of letters and digits; anything else separates. */
const char* skipSeparators(const char* p) {
  while (*p != '\0' && !isAlnum(*p)) {
    ++p;
  }
  return p;
}

size_t wordLength(const char* p) {
  size_t len = 0;
  while (isAlnum(p[len])) {
    ++len;
  }
  return len;
}

}  // namespace

bool matches(const char* ident, const char* name, const char* query) {
  char folded_ident[kMaxFoldedLen];
  char folded_name[kMaxFoldedLen];
  fold(ident, SIZE_MAX, folded_ident, sizeof(folded_ident));
  fold(name, SIZE_MAX, folded_name, sizeof(folded_name));

  const char* word = skipSeparators(query);
  while (*word != '\0') {
    const size_t len = wordLength(word);
    // A folded ident or name holds at most kMaxFoldedLen - 1 chars, so a
    // longer word can't be in either. Checking it here, rather than folding
    // a cut-down prefix, keeps a long word from over-matching.
    if (len >= kMaxFoldedLen) {
      return false;
    }
    char folded_word[kMaxFoldedLen];
    fold(word, len, folded_word, sizeof(folded_word));
    if (std::strstr(folded_ident, folded_word) == nullptr &&
        std::strstr(folded_name, folded_word) == nullptr) {
      return false;
    }
    word = skipSeparators(word + len);
  }
  return true;
}

}  // namespace services::airport_search
