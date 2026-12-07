// Fuzz SQL range parsing: pqxx::from_string<pqxx::range<T>>(), with a
// to_string round-trip on every value that parsed.
#include <cstdlib>
#include <string>

#include "fuzz_common.hxx"

namespace
{
template<typename T> void check(std::string const &text)
{
  fuzz::attempt([&] {
    auto const r{pqxx::from_string<pqxx::range<T>>(text)};
    (void)r.empty();
    auto const out{pqxx::to_string(r)};
    auto const again{pqxx::from_string<pqxx::range<T>>(out)};
    // A range libpqxx printed must read back as the same range.  A NaN
    // bound (double accepts "nan") never compares equal, not even to itself,
    // so compare only a range that equals itself.
    if (r == r and not(again == r))
      std::abort();
  });
}
} // namespace

extern "C" int LLVMFuzzerTestOneInput(std::uint8_t const *data, std::size_t size)
{
  std::string const text(reinterpret_cast<char const *>(data), size);
  check<int>(text);
  check<long long>(text);
  check<double>(text);
  return 0;
}
