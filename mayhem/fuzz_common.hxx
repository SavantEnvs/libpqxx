// Shared helpers for the libpqxx fuzz harnesses (mayhem integration layer).
#ifndef PQXX_MAYHEM_FUZZ_COMMON_HXX
#define PQXX_MAYHEM_FUZZ_COMMON_HXX

#include <cstddef>
#include <cstdint>
#include <string_view>

#include <pqxx/pqxx>

namespace fuzz
{
// The client encodings a libpqxx parser accepts.  `encoding_group::unknown`
// is rejected by contract (usage_error), so it is not offered.
inline constexpr pqxx::encoding_group encodings[]{
  pqxx::encoding_group::ascii_safe, pqxx::encoding_group::two_tier,
  pqxx::encoding_group::gb18030, pqxx::encoding_group::sjis,
  pqxx::encoding_group::shift_jis_2004,
};

// Run one parse.  Parse errors (pqxx::failure) are the library's documented
// reaction to bad text and are swallowed; pqxx::internal_error means libpqxx
// caught itself in an inconsistent state (a bug), so it propagates and aborts,
// as does any non-pqxx exception.
template<typename F> inline void attempt(F &&f)
{
  try
  {
    f();
  }
  catch (pqxx::internal_error const &)
  {
    throw;
  }
  catch (pqxx::failure const &)
  {}
}
} // namespace fuzz

#endif
