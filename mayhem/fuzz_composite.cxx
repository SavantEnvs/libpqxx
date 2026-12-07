// Fuzz composite (row) value parsing: pqxx::parse_composite().
// Input: byte 0 selects the client encoding group, the rest is the composite
// text as a server would send it in a result field.
#include <optional>
#include <string>

#include "fuzz_common.hxx"

extern "C" int LLVMFuzzerTestOneInput(std::uint8_t const *data, std::size_t size)
{
  if (size < 1)
    return -1;
  auto const enc{fuzz::encodings[data[0] % std::size(fuzz::encodings)]};
  std::string const text(reinterpret_cast<char const *>(data) + 1, size - 1);
  pqxx::conversion_context const ctx{enc};

  fuzz::attempt([&] {
    std::optional<int> a;
    std::string b;
    std::optional<double> c;
    pqxx::parse_composite(ctx, text, a, b, c);
  });
  fuzz::attempt([&] {
    std::string a;
    std::optional<std::string> b;
    pqxx::parse_composite(ctx, text, a, b);
  });
  fuzz::attempt([&] {
    long long a{};
    bool b{};
    std::string c;
    std::optional<long> d;
    pqxx::parse_composite(ctx, text, a, b, c, d);
  });
  fuzz::attempt([&] {
    std::string a;
    pqxx::parse_composite(ctx, text, a);
  });
  return 0;
}
