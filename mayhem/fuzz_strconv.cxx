// Fuzz pqxx::from_string<T>() for the scalar types a result field converts
// to: integers, floats, bool, bytea (pqxx::bytes, hex and escape formats)
// and dates (std::chrono::year_month_day).  Parsed values are printed with
// to_string and read back.
#include <chrono>
#include <cstdlib>
#include <string>

#include "fuzz_common.hxx"

namespace
{
template<typename T> void roundtrip(std::string const &text)
{
  fuzz::attempt([&] {
    auto const v{pqxx::from_string<T>(text)};
    auto const out{pqxx::to_string(v)};
    auto const again{pqxx::from_string<T>(out)};
    if constexpr (std::is_floating_point_v<T>)
    {
      if (v == v and not(again == v))
        std::abort();
    }
    else if (not(again == v))
      std::abort();
  });
}
} // namespace

extern "C" int LLVMFuzzerTestOneInput(std::uint8_t const *data, std::size_t size)
{
  std::string const text(reinterpret_cast<char const *>(data), size);
  roundtrip<short>(text);
  roundtrip<int>(text);
  roundtrip<long long>(text);
  roundtrip<unsigned>(text);
  roundtrip<unsigned long long>(text);
  roundtrip<float>(text);
  roundtrip<double>(text);
  roundtrip<long double>(text);
  roundtrip<bool>(text);
  roundtrip<pqxx::bytes>(text);
  roundtrip<std::chrono::year_month_day>(text);
  return 0;
}
