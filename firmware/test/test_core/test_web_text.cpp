// Phone portal text helpers: form decoding and HTML escaping.
#include <unity.h>

#include <cstring>

#include "core_suites.h"
#include "web_text.h"

namespace {

void test_url_decode() {
  char a[] = "My+Home%21%2b%e2%82%ac";
  TEST_ASSERT_TRUE(pet::urlDecodeInPlace(a));
  TEST_ASSERT_EQUAL_STRING("My Home!+\xe2\x82\xac", a);  // UTF-8 euro sign survives
  char bad1[] = "x%2";
  TEST_ASSERT_FALSE(pet::urlDecodeInPlace(bad1));
  char bad2[] = "x%zz";
  TEST_ASSERT_FALSE(pet::urlDecodeInPlace(bad2));
  char bad3[] = "%";
  TEST_ASSERT_FALSE(pet::urlDecodeInPlace(bad3));
  char empty[] = "";
  TEST_ASSERT_TRUE(pet::urlDecodeInPlace(empty));
  TEST_ASSERT_EQUAL_STRING("", empty);
}

void test_parse_form_fields() {
  char body[] = "ssid=Caf%C3%A9+Wifi&pass=a%26b%3Dc&&noeq&bad=%zz&x=";
  pet::FormFields f = pet::parseForm(body);
  TEST_ASSERT_EQUAL_UINT8(3, f.n);
  TEST_ASSERT_EQUAL_STRING("Caf\xc3\xa9 Wifi", f.get("ssid"));
  TEST_ASSERT_EQUAL_STRING("a&b=c", f.get("pass"));  // encoded separators stay data
  TEST_ASSERT_EQUAL_STRING("", f.get("x"));
  TEST_ASSERT_NULL(f.get("bad"));
  TEST_ASSERT_NULL(f.get("noeq"));
  TEST_ASSERT_NULL(f.get("missing"));
}

void test_parse_form_caps_fields() {
  char body[] = "a=1&b=2&c=3&d=4&e=5";
  pet::FormFields f = pet::parseForm(body);
  TEST_ASSERT_EQUAL_UINT8(pet::kMaxFormFields, f.n);
  TEST_ASSERT_EQUAL_STRING("4", f.get("d"));
  TEST_ASSERT_NULL(f.get("e"));
  char empty[] = "";
  TEST_ASSERT_EQUAL_UINT8(0, pet::parseForm(empty).n);
}

void test_escape_html() {
  char out[64];
  pet::escapeHtml("<a href=\"x\">'&'</a>", out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("&lt;a href=&quot;x&quot;&gt;&#39;&amp;&#39;&lt;/a&gt;", out);
  pet::escapeHtml("Caf\xc3\xa9\x01\x7f!", out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("Caf\xc3\xa9  !", out);  // UTF-8 kept, control chars blanked
  pet::escapeHtml(nullptr, out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("", out);
}

void test_escape_html_truncates_whole_entities() {
  char out[8];
  pet::escapeHtml("ab&cdef", out, sizeof(out));  // "ab&amp;" needs 8 with NUL: the entity fits
  TEST_ASSERT_EQUAL_STRING("ab&amp;", out);
  pet::escapeHtml("abc&def", out, sizeof(out));  // "abc&amp;" would need 9: stop before it
  TEST_ASSERT_EQUAL_STRING("abc", out);
  char one[1];
  pet::escapeHtml("x", one, sizeof(one));
  TEST_ASSERT_EQUAL_STRING("", one);
}

}  // namespace

void run_web_text_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_url_decode);
  RUN_TEST(test_parse_form_fields);
  RUN_TEST(test_parse_form_caps_fields);
  RUN_TEST(test_escape_html);
  RUN_TEST(test_escape_html_truncates_whole_entities);
}
