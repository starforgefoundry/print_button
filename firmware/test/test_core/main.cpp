#include <unity.h>

#include "button-app.h"
#include "display.h"
#include "server-address.h"

namespace {
const std::string PLATE_READY =
    R"({"v":1,"etag":"8f2c","state":"plate_ready","led":{"color":"00ff00","pattern":"pulse"},)"
    R"("lines":["Bracket v3 x4","Done - hold"],"press":{"action":"clear_bed","bed_rev":41,"hold_ms":1000},"identify":false,"poll_ms":3000})";
const std::string PLATE_READY_AGAIN =
    R"({"v":1,"etag":"9a","led":{"color":"00ff00","pattern":"pulse"},"lines":["Bracket v3 x4","Done - hold"],)"
    R"("press":{"action":"clear_bed","bed_rev":43,"hold_ms":1000}})";
const std::string CLEAR_PENDING =
    R"({"v":1,"etag":"a1","led":{"color":"00ff00","pattern":"fast"},"lines":["Rover arm","Start in 12s"],)"
    R"("press":{"action":"cancel_clear","bed_rev":42,"hold_ms":0}})";
const std::string IDENTIFY =
    R"({"v":1,"etag":"b2","led":{"color":"000000","pattern":"off"},"lines":["P1S 1","Idle"],"identify":true})";

const Call POLL{};
const Reply NO_ANSWER{0, "", CallError::NO_ANSWER};

void connect(ButtonApp &app, const std::string &state) {
  app.setLink(Link::ONLINE, "192.0.2.7");
  app.onReply(0, POLL, {200, state});
  app.tick(0, false);
}

void assertPress(PressAction action, int64_t bedRev, const std::optional<Call> &call) {
  TEST_ASSERT_TRUE(call.has_value());
  TEST_ASSERT_TRUE(call->press == std::optional<Press>(Press{action, bedRev, action == PressAction::CLEAR_BED ? 1000u : 0u}));
}

void assertNoPress(const ButtonApp &app, uint32_t now) {
  const auto call = app.nextCall(now);
  TEST_ASSERT_FALSE(call && call->press);
}

void assertLines(const char *first, const char *second, const View &view) {
  TEST_ASSERT_EQUAL_STRING(first, view.lines[0].c_str());
  TEST_ASSERT_EQUAL_STRING(second, view.lines[1].c_str());
}

void reads_server_state() {
  const auto state = ButtonState::parse(PLATE_READY);
  TEST_ASSERT_TRUE(state.has_value());
  TEST_ASSERT_EQUAL_STRING("8f2c", state->etag.c_str());
  TEST_ASSERT_EQUAL_HEX32(0x00FF00, state->led.color);
  TEST_ASSERT_TRUE(state->led.pattern == LedPattern::PULSE);
  TEST_ASSERT_EQUAL_STRING("Bracket v3 x4", state->lines[0].c_str());
  TEST_ASSERT_EQUAL_STRING(R"({"action":"clear_bed","bed_rev":41,"hold_ms":1000})", state->press->toJson().c_str());
  TEST_ASSERT_EQUAL_UINT32(3000, state->pollMs);
}

void refuses_a_different_protocol_version() { TEST_ASSERT_FALSE(ButtonState::parse(R"({"v":2,"lines":["a","b"]})")); }

void permits_no_press_for_an_unknown_action() {
  const auto state = ButtonState::parse(R"({"v":1,"lines":["a","b"],"press":{"action":"stop","bed_rev":1,"hold_ms":0}})");
  TEST_ASSERT_TRUE(state.has_value());
  TEST_ASSERT_FALSE(state->press.has_value());
}

void replaces_text_that_is_not_ascii() {
  const auto state = ButtonState::parse(R"({"v":1,"lines":["a\u00e9b\n","b"]})");
  TEST_ASSERT_EQUAL_STRING("a??b?", state->lines[0].c_str());
}

void limits_the_poll_time() {
  TEST_ASSERT_EQUAL_UINT32(500, ButtonState::parse(R"({"v":1,"lines":["a","b"],"poll_ms":0})")->pollMs);
  TEST_ASSERT_EQUAL_UINT32(30000, ButtonState::parse(R"({"v":1,"lines":["a","b"],"poll_ms":9999999})")->pollMs);
}

void polls_at_the_time_from_the_server_with_the_etag() {
  ButtonApp app;
  app.setLink(Link::ONLINE, "");
  TEST_ASSERT_EQUAL_STRING("", app.nextCall(0)->etag.c_str());
  app.onReply(100, POLL, {200, PLATE_READY});
  TEST_ASSERT_FALSE(app.nextCall(3099).has_value());
  TEST_ASSERT_EQUAL_STRING("8f2c", app.nextCall(3100)->etag.c_str());
}

void keeps_the_state_after_not_modified() {
  ButtonApp app;
  connect(app, PLATE_READY);
  app.onReply(10, POLL, NO_ANSWER);
  app.onReply(20, POLL, NO_ANSWER);
  app.onReply(30, POLL, {304, ""});
  app.onReply(40, POLL, NO_ANSWER);
  assertLines("Bracket v3 x4", "Done - hold", app.tick(50, false));
}

void hold_of_one_second_clears_the_bed_one_time() {
  ButtonApp app;
  connect(app, PLATE_READY);
  app.tick(100, true);
  TEST_ASSERT_EQUAL_FLOAT(0.5f, app.tick(600, true).hold);
  app.tick(1099, true);
  assertNoPress(app, 1099);
  TEST_ASSERT_EQUAL_FLOAT(1, app.tick(1100, true).hold);
  const auto call = app.nextCall(1100);
  assertPress(PressAction::CLEAR_BED, 41, call);

  app.onReply(1200, *call, {200, CLEAR_PENDING});
  app.tick(1200, true);
  app.tick(3000, true);
  app.tick(3100, false);
  assertNoPress(app, 3100);
}

void short_press_does_not_clear_the_bed() {
  ButtonApp app;
  connect(app, PLATE_READY);
  app.tick(100, true);
  TEST_ASSERT_EQUAL_FLOAT(0, app.tick(900, false).hold);
  app.tick(1200, false);
  assertNoPress(app, 1200);
}

void hold_stops_when_the_bed_revision_changes() {
  ButtonApp app;
  connect(app, PLATE_READY);
  app.tick(100, true);
  app.onReply(500, POLL, {200, PLATE_READY_AGAIN});
  app.tick(600, true);
  app.tick(2000, true);
  assertNoPress(app, 2000);
}

void press_needs_a_state_that_the_display_showed() {
  ButtonApp app;
  connect(app, IDENTIFY);
  app.onReply(100, POLL, {200, CLEAR_PENDING});
  app.tick(100, true);
  assertNoPress(app, 100);
}

void short_press_cancels_the_clear() {
  ButtonApp app;
  connect(app, CLEAR_PENDING);
  app.tick(100, true);
  assertPress(PressAction::CANCEL_CLEAR, 42, app.nextCall(100));
}

void stale_press_shows_the_new_state_and_is_not_sent_again() {
  ButtonApp app;
  connect(app, CLEAR_PENDING);
  app.tick(100, true);
  app.onReply(200, *app.nextCall(100), {409, PLATE_READY_AGAIN});
  assertLines("Bracket v3 x4", "Done - hold", app.tick(200, true));
  assertNoPress(app, 200);
}

void shows_no_server_after_three_failed_calls() {
  ButtonApp app;
  connect(app, PLATE_READY);
  app.onReply(10, POLL, NO_ANSWER);
  app.onReply(20, POLL, {502, "<html>"});
  assertLines("Bracket v3 x4", "Done - hold", app.tick(20, false));
  app.onReply(30, POLL, NO_ANSWER);
  assertLines("No server", "No answer", app.tick(30, true));
  app.tick(2000, true);
  assertNoPress(app, 2000);
}

void refused_token_shows_setup_at_once() {
  ButtonApp app;
  connect(app, PLATE_READY);
  app.onReply(10, POLL, {401, ""});
  assertLines("Setup", "Token refused 192.0.2.7", app.tick(10, false));
  TEST_ASSERT_TRUE(app.nextCall(5000).has_value());
}

void clear_needs_one_second_when_the_server_permits_less() {
  ButtonApp app;
  connect(app, R"({"v":1,"lines":["a","b"],"press":{"action":"clear_bed","bed_rev":41,"hold_ms":0}})");
  app.tick(100, true);
  app.tick(1099, true);
  assertNoPress(app, 1099);
}

void lost_wifi_removes_a_press_that_waits() {
  ButtonApp app;
  connect(app, CLEAR_PENDING);
  app.tick(100, true);
  app.setLink(Link::NO_WIFI, "printbutton-a1b2c3");
  assertLines("No Wi-Fi", "printbutton-a1b2c3", app.tick(200, false));
  TEST_ASSERT_FALSE(app.nextCall(5000).has_value());
  app.setLink(Link::ONLINE, "192.0.2.7");
  assertNoPress(app, 5000);
}

void setup_shows_the_address() {
  ButtonApp app;
  app.setLink(Link::SETUP, "192.0.2.7");
  assertLines("Setup", "192.0.2.7", app.tick(0, true));
  TEST_ASSERT_FALSE(app.nextCall(0).has_value());
}

void identify_flashes_white() {
  ButtonApp app;
  connect(app, IDENTIFY);
  const Led led = app.view().led;
  TEST_ASSERT_EQUAL_HEX32(0xFFFFFF, ledColorAt(led, 0));
  TEST_ASSERT_EQUAL_HEX32(0, ledColorAt(led, 125));
}

void pulse_changes_the_brightness() {
  const Led led{0x00FF00, LedPattern::PULSE};
  TEST_ASSERT_EQUAL_HEX32(0x001900, ledColorAt(led, 0));
  TEST_ASSERT_EQUAL_HEX32(0x00FF00, ledColorAt(led, 1000));
}

void long_text_moves_to_its_end_and_starts_again() {
  Marquee marquee;
  const std::string text(20, 'x');
  TEST_ASSERT_EQUAL_INT(0, marquee.offsetAt(text, 1000));
  TEST_ASSERT_EQUAL_INT(0, marquee.offsetAt(text, 2499));
  TEST_ASSERT_EQUAL_INT(16, marquee.offsetAt(text, 2900));
  TEST_ASSERT_EQUAL_INT(32, marquee.offsetAt(text, 4000));
  TEST_ASSERT_EQUAL_INT(0, marquee.offsetAt(text, 4800));
}

void text_of_sixteen_characters_does_not_move() {
  Marquee marquee;
  const std::string text(16, 'x');
  marquee.offsetAt(text, 0);
  TEST_ASSERT_EQUAL_INT(0, marquee.offsetAt(text, 2000));
}

void accepts_only_permitted_server_addresses() {
  const std::string testHost = "192.0.2.10";
  TEST_ASSERT_EQUAL_STRING("https://farm.example.com", normalizeServerAddress("https://farm.example.com/", "")->c_str());
  TEST_ASSERT_TRUE(normalizeServerAddress("https://farm.example.com:8443", ""));
  TEST_ASSERT_TRUE(normalizeServerAddress("http://192.0.2.10:8080", testHost));
  TEST_ASSERT_FALSE(normalizeServerAddress("http://192.0.2.10:8080", ""));
  TEST_ASSERT_FALSE(normalizeServerAddress("http://192.0.2.11", testHost));
  TEST_ASSERT_FALSE(normalizeServerAddress("http://192.0.2.10@farm.example.com", testHost));
  TEST_ASSERT_FALSE(normalizeServerAddress("https://farm.example.com/path", ""));
  TEST_ASSERT_FALSE(normalizeServerAddress("farm.example.com", ""));
  TEST_ASSERT_FALSE(normalizeServerAddress("http://", ""));
  TEST_ASSERT_FALSE(normalizeServerAddress("", ""));
}

void refuses_a_token_that_can_break_the_header() {
  TEST_ASSERT_TRUE(isValidToken("Ab9-_=+/."));
  TEST_ASSERT_FALSE(isValidToken("abc\r\nHost: x"));
  TEST_ASSERT_FALSE(isValidToken(""));
}
}  // namespace

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(reads_server_state);
  RUN_TEST(refuses_a_different_protocol_version);
  RUN_TEST(permits_no_press_for_an_unknown_action);
  RUN_TEST(replaces_text_that_is_not_ascii);
  RUN_TEST(limits_the_poll_time);
  RUN_TEST(polls_at_the_time_from_the_server_with_the_etag);
  RUN_TEST(keeps_the_state_after_not_modified);
  RUN_TEST(hold_of_one_second_clears_the_bed_one_time);
  RUN_TEST(short_press_does_not_clear_the_bed);
  RUN_TEST(hold_stops_when_the_bed_revision_changes);
  RUN_TEST(press_needs_a_state_that_the_display_showed);
  RUN_TEST(short_press_cancels_the_clear);
  RUN_TEST(stale_press_shows_the_new_state_and_is_not_sent_again);
  RUN_TEST(shows_no_server_after_three_failed_calls);
  RUN_TEST(refused_token_shows_setup_at_once);
  RUN_TEST(clear_needs_one_second_when_the_server_permits_less);
  RUN_TEST(lost_wifi_removes_a_press_that_waits);
  RUN_TEST(setup_shows_the_address);
  RUN_TEST(identify_flashes_white);
  RUN_TEST(pulse_changes_the_brightness);
  RUN_TEST(long_text_moves_to_its_end_and_starts_again);
  RUN_TEST(text_of_sixteen_characters_does_not_move);
  RUN_TEST(accepts_only_permitted_server_addresses);
  RUN_TEST(refuses_a_token_that_can_break_the_header);
  return UNITY_END();
}
