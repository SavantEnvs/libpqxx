// Fuzz SQL array literal parsing: pqxx::array<> and pqxx::array_parser.
// Input: byte 0 selects the client encoding group, the rest is the array text
// as a server would send it in a result field.
#include <optional>
#include <string>

#include "fuzz_common.hxx"

extern "C" int LLVMFuzzerTestOneInput(std::uint8_t const *data, std::size_t size)
{
  if (size < 1)
    return -1;
  auto const enc{fuzz::encodings[data[0] % std::size(fuzz::encodings)]};
  std::string const text(reinterpret_cast<char const *>(data) + 1, size - 1);

  fuzz::attempt([&] {
    pqxx::array<std::optional<std::string>, 1> const a{text, enc};
    std::size_t total{0};
    for (auto const &e : a) total += e ? e->size() : 0;
    (void)total;
  });
  fuzz::attempt([&] {
    pqxx::array<int, 2> const a{text, enc};
    long long sum{0};
    for (int const e : a) sum += e;
    (void)sum;
    (void)a.sizes();
  });
  fuzz::attempt([&] { pqxx::array<double, 1> const a{text, enc}; });
  fuzz::attempt([&] { pqxx::array<std::string, 3> const a{text, enc}; });

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
  fuzz::attempt([&] {
    pqxx::array_parser p{text, enc};
    // Each step consumes input, so this terminates; the parser itself must
    // eventually say "done" (a parser that never does is a hang finding).
    for (;;)
    {
      auto const [j, v]{p.get_next()};
      if (j == pqxx::array_parser::juncture::done)
        break;
    }
  });
#pragma clang diagnostic pop
  return 0;
}
