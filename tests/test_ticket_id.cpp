// Ticket ID rules: BR-24 (format, integer storage) and BR-28 (case-insensitive search parsing).
#include "TestFramework.hpp"
#include "hellha/domain/TicketId.hpp"

using hellha::domain::formatTicketId;
using hellha::domain::parseTicketId;

HELLHA_TEST(ticket_id_formats_as_hl_with_six_digits) {  // BR-24
  HELLHA_ASSERT(formatTicketId(9) == "HL-000009");
  HELLHA_ASSERT(formatTicketId(123456) == "HL-123456");
}

HELLHA_TEST(ticket_id_parse_is_case_insensitive_and_returns_the_integer) {  // BR-28
  long long id = 0;
  HELLHA_ASSERT(parseTicketId("HL-000012", id) && id == 12);
  HELLHA_ASSERT(parseTicketId("hl-000012", id) && id == 12);
  HELLHA_ASSERT(parseTicketId("  Hl-000007  ", id) && id == 7);
}

HELLHA_TEST(ticket_id_parse_rejects_malformed_input) {  // BR-28
  long long id = 0;
  for (const char* bad :
       {"", "HL-12", "HL000012", "XX-000012", "HL-00001a", "HL-0000123", "HL-000000", "12"})
    HELLHA_ASSERT(!parseTicketId(bad, id));
}
