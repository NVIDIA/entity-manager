#include "entity_manager/dbus_interface.hpp"
#include "entity_manager/utils.hpp"
#include "utils.hpp"

#include <nlohmann/json.hpp>

#include <string>
#include <variant>

#include "gtest/gtest.h"

using namespace std::string_literals;

TEST(TemplateCharReplace, replaceIndex)
{
    nlohmann::json j = {{"foo", "$index"}};
    DBusInterface data;
    data["BUS"] = 23;

    em_utils::templateCharReplace(j, data, 3);

    EXPECT_EQ(3, j["foo"]);
}

TEST(TemplateCharReplace, replaceOneInt)
{
    nlohmann::json j = {{"foo", "$bus"}};
    DBusInterface data;
    data["BUS"] = 23;

    em_utils::templateCharReplace(j, data, 0);

    nlohmann::json expected = 23;
    EXPECT_EQ(expected, j["foo"]);
}

TEST(TemplateCharReplace, replaceOneStr)
{
    nlohmann::json j = {{"foo", "$TEST"}};
    DBusInterface data;
    data["TEST"] = std::string("Test");

    em_utils::templateCharReplace(j, data, 0);

    nlohmann::json expected = "Test";
    EXPECT_EQ(expected, j["foo"]);
}

TEST(TemplateCharReplace, replaceOneAllDigitStrStaysString)
{
    nlohmann::json j = {{"foo", "$BOARD_SERIAL_NUMBER"}};
    DBusInterface data;
    data["BOARD_SERIAL_NUMBER"] = std::string("1640430000000");

    em_utils::templateCharReplace(j, data, 0);

    nlohmann::json expected = "1640430000000";
    EXPECT_EQ(expected, j["foo"]);
    EXPECT_TRUE(j["foo"].is_string());
}

TEST(TemplateCharReplace, replaceSecondStr)
{
    nlohmann::json j = {{"foo", "the $TEST"}};
    DBusInterface data;
    data["TEST"] = std::string("Test");

    em_utils::templateCharReplace(j, data, 0);

    nlohmann::json expected = "the Test";
    EXPECT_EQ(expected, j["foo"]);
}

TEST(TemplateCharReplace, replaceMiddleStr)
{
    nlohmann::json j = {{"foo", "the $TEST worked"}};
    DBusInterface data;
    data["TEST"] = std::string("Test");

    em_utils::templateCharReplace(j, data, 0);

    nlohmann::json expected = "the Test worked";
    EXPECT_EQ(expected, j["foo"]);
}

TEST(TemplateCharReplace, replaceLastStr)
{
    nlohmann::json j = {{"foo", "the Test $TEST"}};
    DBusInterface data;
    data["TEST"] = 23;

    em_utils::templateCharReplace(j, data, 0);

    nlohmann::json expected = "the Test 23";
    EXPECT_EQ(expected, j["foo"]);
}

TEST(TemplateCharReplace, replaceNumericStrAsStr)
{
    nlohmann::json j = {{"foo", "$BOARD_SERIAL_NUMBER"}};
    DBusInterface data;
    data["BOARD_SERIAL_NUMBER"] = std::string("1234567890");

    em_utils::templateCharReplace(j, data, 0);

    EXPECT_TRUE(j["foo"].is_string());
    EXPECT_EQ("1234567890", j["foo"]);
}

TEST(TemplateCharReplace, increment)
{
    nlohmann::json j = {{"foo", "3 plus 1 equals $TEST + 1"}};
    DBusInterface data;
    data["TEST"] = 3;

    em_utils::templateCharReplace(j, data, 0);

    nlohmann::json expected = "3 plus 1 equals 4";
    EXPECT_EQ(expected, j["foo"]);
}

TEST(TemplateCharReplace, incrementIndex)
{
    nlohmann::json j = {{"foo", "$index + 3"}};
    DBusInterface data;

    em_utils::templateCharReplace(j, data, 2);

    nlohmann::json expected = 5;
    EXPECT_EQ(expected, j["foo"]);
}

TEST(TemplateCharReplace, decrement)
{
    nlohmann::json j = {{"foo", "3 minus 1 equals $TEST - 1 !"}};
    DBusInterface data;
    data["TEST"] = 3;

    em_utils::templateCharReplace(j, data, 0);

    nlohmann::json expected = "3 minus 1 equals 2 !";
    EXPECT_EQ(expected, j["foo"]);
}

TEST(TemplateCharReplace, modulus)
{
    nlohmann::json j = {{"foo", "3 mod 2 equals $TEST % 2"}};
    DBusInterface data;
    data["TEST"] = 3;

    em_utils::templateCharReplace(j, data, 0);

    nlohmann::json expected = "3 mod 2 equals 1";
    EXPECT_EQ(expected, j["foo"]);
}

TEST(TemplateCharReplace, multiply)
{
    nlohmann::json j = {{"foo", "3 * 2 equals $TEST * 2"}};
    DBusInterface data;
    data["TEST"] = 3;

    em_utils::templateCharReplace(j, data, 0);

    nlohmann::json expected = "3 * 2 equals 6";
    EXPECT_EQ(expected, j["foo"]);
}

TEST(TemplateCharReplace, divide)
{
    nlohmann::json j = {{"foo", "4 / 2 equals $TEST / 2"}};
    DBusInterface data;
    data["TEST"] = 4;

    em_utils::templateCharReplace(j, data, 0);

    nlohmann::json expected = "4 / 2 equals 2";
    EXPECT_EQ(expected, j["foo"]);
}

TEST(TemplateCharReplace, multiMath)
{
    nlohmann::json j = {{"foo", "4 * 2 % 6 equals $TEST * 2 % 6"}};
    DBusInterface data;
    data["TEST"] = 4;

    em_utils::templateCharReplace(j, data, 0);

    nlohmann::json expected = "4 * 2 % 6 equals 2";
    EXPECT_EQ(expected, j["foo"]);
}

TEST(TemplateCharReplace, twoReplacements)
{
    nlohmann::json j = {{"foo", "$FOO $BAR"}};
    DBusInterface data;
    data["FOO"] = std::string("foo");
    data["BAR"] = std::string("bar");

    em_utils::templateCharReplace(j, data, 0);

    nlohmann::json expected = "foo bar";
    EXPECT_EQ(expected, j["foo"]);
}

TEST(TemplateCharReplace, twoReplacementsWithMath)
{
    nlohmann::json j = {{"foo", "4 / 2 equals $TEST / 2 $BAR"}};
    DBusInterface data;
    data["TEST"] = 4;
    data["BAR"] = std::string("bar");

    em_utils::templateCharReplace(j, data, 0);

    nlohmann::json expected = "4 / 2 equals 2 bar";
}

TEST(TemplateCharReplace, twoReplacementsWithMath2)
{
    nlohmann::json j = {{"foo", "4 / 2 equals $ADDRESS / 2 $BAR"}};
    DBusInterface data;
    data["ADDRESS"] = 4;
    data["BAR"] = std::string("bar");

    em_utils::templateCharReplace(j, data, 0);

    nlohmann::json expected = "4 / 2 equals 2 bar";
    EXPECT_EQ(expected, j["foo"]);
}

TEST(TemplateCharReplace, hexWithLeadingZeros)
{
    nlohmann::json j = {{"foo", "0x0023"}};
    DBusInterface data;

    em_utils::templateCharReplace(j, data, 0);

    nlohmann::json expected = 0x0023;
    EXPECT_EQ(expected, j["foo"]);
}

TEST(TemplateCharReplace, hexAndWrongCase)
{
    nlohmann::json j = {{"Address", "0x54"},
                        {"Bus", 15},
                        {"Name", "$bus sensor 0"},
                        {"Type", "SomeType"}};

    DBusInterface data;
    data["BUS"] = 15;

    em_utils::templateCharReplace(j, data, 0);
    nlohmann::json expected = {{"Address", 84},
                               {"Bus", 15},
                               {"Name", "15 sensor 0"},
                               {"Type", "SomeType"}};
    EXPECT_EQ(expected, j);
}

TEST(TemplateCharReplace, replaceSecondAsInt)
{
    nlohmann::json j = {{"foo", "twelve is $TEST"}};
    DBusInterface data;
    data["test"] = 12;

    em_utils::templateCharReplace(j, data, 0);

    nlohmann::json expected = "twelve is 12";
    EXPECT_EQ(expected, j["foo"]);
}

TEST(TemplateCharReplace, replaceVarFollowedByOneChar)
{
    // When $TEST ends 1 char before string end, nextItemIdx == strPtr->size().
    // Boundary check must use >= (not >) to guard .at(nextItemIdx).
    nlohmann::json j = {{"foo", "$TEST_"}};
    DBusInterface data;
    data["TEST"] = 23;

    em_utils::templateCharReplace(j["foo"], data, 0);

    nlohmann::json expected = "23_";
    EXPECT_EQ(expected, j["foo"]);
}

TEST(TemplateCharReplace, replaceVarAtEndOfLongerString)
{
    // Same boundary condition but with prefix text, matching production
    // pattern like "GPU_$INSTANCE_NUMBER (HGX_GPU_SXM_$SXM_INSTANCE_NUMBER)"
    nlohmann::json j = {{"foo", "prefix $TEST_"}};
    DBusInterface data;
    data["TEST"] = std::string("Value");

    em_utils::templateCharReplace(j["foo"], data, 0);

    nlohmann::json expected = "prefix Value_";
    EXPECT_EQ(expected, j["foo"]);
}

TEST(TemplateCharReplace, singleHex)
{
    nlohmann::json j = {{"foo", "0x54"}};
    DBusInterface data;

    em_utils::templateCharReplace(j, data, 0);

    nlohmann::json expected = 84;
    EXPECT_EQ(expected, j["foo"]);
}

TEST(TemplateCharReplace, zeroedOutFRUFieldsAreNotNumbers)
{
    nlohmann::json j = {{"PartNumber", "$BOARD_PART_NUMBER"}};
    DBusInterface data;

    // this represents a zeroed out field in a FRU eeprom
    data["BOARD_PART_NUMBER"] = "00000000000";

    em_utils::templateCharReplace(j, data, 0);

    nlohmann::json expected = "00000000000";
    EXPECT_EQ(expected, j["PartNumber"]);
}

TEST(TemplateCharReplace, leftOverTemplateVars)
{
    nlohmann::json j = {{"foo", "$EXISTENT_VAR and $NON_EXISTENT_VAR"}};

    DBusInterface data;
    data["EXISTENT_VAR"] = std::string("Replaced");

    DBusObject object;
    object["PATH"] = data;

    em_utils::templateCharReplace(j, object, 0);

    // A property still holding an undefined variable is not published.
    EXPECT_FALSE(j.contains("foo"));
}

TEST(HandleLeftOverTemplateVars, replaceLeftOverTemplateVar)
{
    nlohmann::json j = {{"foo", "the Test $TEST is $TESTED"},
                        {"Name", "the Test $TEST is $TESTED"}};

    em_utils::handleLeftOverTemplateVars(j);

    // Name keeps the old behavior: the variables are removed from it.
    nlohmann::json expected = {{"Name", "the Test  is "}};
    EXPECT_EQ(expected, j);
}

TEST(TemplateCharReplace, inlineExpressionInsideString)
{
    nlohmann::json j = "BRD$Instance_GPU$(Instance * 2 + 1)_REC-O";
    DBusInterface data;
    data["Instance"] = 1;

    em_utils::templateCharReplace(j, data, 0);

    EXPECT_EQ("BRD1_GPU3_REC-O", j);
}

TEST(TemplateCharReplace, inlineExpressionTwice)
{
    nlohmann::json j = "$(Instance * 2)-$(Instance * 2 + 1)";
    DBusInterface data;
    data["Instance"] = 2;

    em_utils::templateCharReplace(j, data, 0);

    EXPECT_EQ("4-5", j);
}

TEST(TemplateCharReplace, inlineExpressionWholeValueIsNumber)
{
    nlohmann::json j = "$(Instance * 10 + 11)";
    DBusInterface data;
    data["Instance"] = 1;

    em_utils::templateCharReplace(j, data, 0);

    EXPECT_EQ(21, j);
}

TEST(TemplateCharReplace, inlineExpressionNotEvaluatedIsKept)
{
    DBusInterface data;
    data["Instance"] = 1;
    data["Name"] = std::string("abc");
    data["Range"] = std::string("1-2");

    for (const std::string expr :
         {"$(Missing * 2)", "$(Name * 2)", "$(Range)", "$(Instance *)",
          "$(Instance * 2 +)", "$(Instance 2)", "$(Instance / 0)", "$()",
          "$(Instance * 2"})
    {
        nlohmann::json j = "A" + expr + "B";
        em_utils::templateCharReplace(j, data, 0);
        EXPECT_EQ(nlohmann::json("A" + expr + "B"), j) << expr;
    }
}

TEST(TemplateCharReplace, inlineExpressionNotEvaluatedIsNotPublished)
{
    nlohmann::json j = {{"foo", "GPU$(Missing * 2)_X"},
                        {"bar", "GPU$(Instance * 2)_X"}};
    DBusInterface data;
    data["Instance"] = 1;
    DBusObject object;
    object["PATH"] = data;

    em_utils::templateCharReplace(j, object, 0);

    nlohmann::json expected = {{"bar", "GPU2_X"}};
    EXPECT_EQ(expected, j);
}

TEST(HandleLeftOverTemplateVars, inlineExpressionRemovedFromName)
{
    nlohmann::json j = {{"Name", "GPU$(Missing * 2)_X"}};

    em_utils::handleLeftOverTemplateVars(j);

    nlohmann::json expected = {{"Name", "GPU_X"}};
    EXPECT_EQ(expected, j);
}

TEST(HandleLeftOverTemplateVars, replaceLeftOverTemplateVarObj)
{
    nlohmann::json::object_t j = {{"foo", "the Test $TEST is $TESTED"},
                                  {"bar", "kept"}};

    em_utils::handleLeftOverTemplateVars(j);

    nlohmann::json::object_t expected = {{"bar", "kept"}};
    EXPECT_EQ(expected, j);
}

TEST(HandleLeftOverTemplateVars, replaceLeftOverTemplateVarArr)
{
    nlohmann::json::array_t j = {{{"foo", "the Test $TEST is $TESTED"}},
                                 {{"foo", "kept"}}};

    em_utils::handleLeftOverTemplateVars(j);

    // The first element is left empty, so it is dropped too.
    nlohmann::json::array_t expected = {{{"foo", "kept"}}};
    EXPECT_EQ(expected, j);
}

TEST(HandleLeftOverTemplateVars, replaceLeftOverTemplateVarString)
{
    std::string s = "the Test $TEST is $TESTED";

    em_utils::handleLeftOverTemplateVars(s);

    nlohmann::json expected = "the Test  is ";
    EXPECT_EQ(expected, s);
}

TEST(MatchProbe, stringEqString)
{
    nlohmann::json j = R"("foo")"_json;
    DBusValueVariant v = "foo"s;
    EXPECT_TRUE(matchProbe(j, v));
}

TEST(MatchProbe, stringRegexEqString)
{
    nlohmann::json j = R"("foo*")"_json;
    DBusValueVariant v = "foobar"s;
    EXPECT_TRUE(matchProbe(j, v));
}

TEST(MatchProbe, stringNeqString)
{
    nlohmann::json j = R"("foobar")"_json;
    DBusValueVariant v = "foo"s;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, stringRegexError)
{
    nlohmann::json j = R"("foo[")"_json;
    DBusValueVariant v = "foobar"s;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, stringRegexNotPrefix)
{
    nlohmann::json j = R"("foo(?!bar)...foo")"_json;
    DBusValueVariant v1 = "foobarfoo"s;
    DBusValueVariant v2 = "foofoofoo"s;
    EXPECT_FALSE(matchProbe(j, v1));
    EXPECT_TRUE(matchProbe(j, v2));
}

TEST(MatchProbe, stringZeroNeqFalse)
{
    nlohmann::json j = R"("0")"_json;
    DBusValueVariant v = false;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, stringOneNeqTrue)
{
    nlohmann::json j = R"("1")"_json;
    DBusValueVariant v = true;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, stringElevenNeqTrue)
{
    nlohmann::json j = R"("11")"_json;
    DBusValueVariant v = true;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, stringFalseNeqFalse)
{
    nlohmann::json j = R"("false")"_json;
    DBusValueVariant v = false;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, stringTrueNeqTrue)
{
    nlohmann::json j = R"("true")"_json;
    DBusValueVariant v = true;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, stringFalseNeqTrue)
{
    nlohmann::json j = R"("false")"_json;
    DBusValueVariant v = true;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, stringNeqUint8)
{
    nlohmann::json j = R"("255")"_json;
    DBusValueVariant v = uint8_t(255);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, stringNeqUint8Overflow)
{
    nlohmann::json j = R"("65535")"_json;
    DBusValueVariant v = uint8_t(255);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, stringFalseNeqUint8Zero)
{
    nlohmann::json j = R"("false")"_json;
    DBusValueVariant v = uint8_t(0);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, stringTrueNeqUint8Zero)
{
    nlohmann::json j = R"("true")"_json;
    DBusValueVariant v = uint8_t(1);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, stringNeqUint32)
{
    nlohmann::json j = R"("11")"_json;
    DBusValueVariant v = uint32_t(11);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, stringNeqInt32)
{
    nlohmann::json j = R"("-11")"_json;
    DBusValueVariant v = int32_t(-11);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, stringRegexNeqInt32)
{
    nlohmann::json j = R"("1*4")"_json;
    DBusValueVariant v = int32_t(124);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, stringNeqUint64)
{
    nlohmann::json j = R"("foo")"_json;
    DBusValueVariant v = uint64_t(65535);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, stringNeqDouble)
{
    nlohmann::json j = R"("123.4")"_json;
    DBusValueVariant v = double(123.4);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, stringNeqEmpty)
{
    nlohmann::json j = R"("-123.4")"_json;
    DBusValueVariant v;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, stringNeqArray)
{
    nlohmann::json j = R"("-123.4")"_json;
    DBusValueVariant v = std::vector<uint8_t>{1, 2};
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, boolNeqString)
{
    nlohmann::json j = R"(false)"_json;
    DBusValueVariant v = "false"s;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, trueEqTrue)
{
    nlohmann::json j = R"(true)"_json;
    DBusValueVariant v = true;
    EXPECT_TRUE(matchProbe(j, v));
}

TEST(MatchProbe, falseEqFalse)
{
    nlohmann::json j = R"(false)"_json;
    DBusValueVariant v = false;
    EXPECT_TRUE(matchProbe(j, v));
}

TEST(MatchProbe, trueNeqFalse)
{
    nlohmann::json j = R"(true)"_json;
    DBusValueVariant v = false;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, trueNeqInt32Zero)
{
    nlohmann::json j = R"(true)"_json;
    DBusValueVariant v = int32_t(0);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, trueNeqInt32NegativeOne)
{
    nlohmann::json j = R"(true)"_json;
    DBusValueVariant v = int32_t(-1);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, falseNeqUint32One)
{
    nlohmann::json j = R"(false)"_json;
    DBusValueVariant v = uint32_t(1);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, falseNeqUint32Zero)
{
    nlohmann::json j = R"(false)"_json;
    DBusValueVariant v = uint32_t(0);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, trueNeqDoubleNegativeOne)
{
    nlohmann::json j = R"(true)"_json;
    DBusValueVariant v = double(-1.1);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, trueNeqDoubleOne)
{
    nlohmann::json j = R"(true)"_json;
    DBusValueVariant v = double(1.0);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, falseNeqDoubleOne)
{
    nlohmann::json j = R"(false)"_json;
    DBusValueVariant v = double(1.0);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, falseNeqDoubleZero)
{
    nlohmann::json j = R"(false)"_json;
    DBusValueVariant v = double(0.0);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, falseNeqEmpty)
{
    nlohmann::json j = R"(false)"_json;
    DBusValueVariant v;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, trueNeqEmpty)
{
    nlohmann::json j = R"(true)"_json;
    DBusValueVariant v;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, trueNeqArray)
{
    nlohmann::json j = R"(true)"_json;
    DBusValueVariant v = std::vector<uint8_t>{1, 2};
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, uintNeqString)
{
    nlohmann::json j = R"(11)"_json;
    DBusValueVariant v = "11"s;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, uintNeqTrue)
{
    nlohmann::json j = R"(1)"_json;
    DBusValueVariant v = true;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, uintNeqFalse)
{
    nlohmann::json j = R"(0)"_json;
    DBusValueVariant v = false;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, uintEqUint8)
{
    nlohmann::json j = R"(11)"_json;
    DBusValueVariant v = uint8_t(11);
    EXPECT_TRUE(matchProbe(j, v));
}

TEST(MatchProbe, uintNeqUint8)
{
    nlohmann::json j = R"(11)"_json;
    DBusValueVariant v = uint8_t(12);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, uintNeqUint8Overflow)
{
    nlohmann::json j = R"(65535)"_json;
    DBusValueVariant v = uint8_t(255);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, uintEqInt8)
{
    nlohmann::json j = R"(11)"_json;
    DBusValueVariant v = int8_t(11);
    EXPECT_TRUE(matchProbe(j, v));
}

TEST(MatchProbe, uintEqDouble)
{
    nlohmann::json j = R"(11)"_json;
    DBusValueVariant v = double(11.0);
    EXPECT_TRUE(matchProbe(j, v));
}

TEST(MatchProbe, uintNeqDouble)
{
    nlohmann::json j = R"(11)"_json;
    DBusValueVariant v = double(11.7);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, uintNeqEmpty)
{
    nlohmann::json j = R"(11)"_json;
    DBusValueVariant v;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, uintNeqArray)
{
    nlohmann::json j = R"(11)"_json;
    DBusValueVariant v = std::vector<uint8_t>{11};
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, intNeqString)
{
    nlohmann::json j = R"(-11)"_json;
    DBusValueVariant v = "-11"s;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, intNeqTrue)
{
    nlohmann::json j = R"(-1)"_json;
    DBusValueVariant v = true;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, intNeqUint8)
{
    nlohmann::json j = R"(-11)"_json;
    DBusValueVariant v = uint8_t(11);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, intEqInt8)
{
    nlohmann::json j = R"(-11)"_json;
    DBusValueVariant v = int8_t(-11);
    EXPECT_TRUE(matchProbe(j, v));
}

TEST(MatchProbe, intNeqDouble)
{
    nlohmann::json j = R"(-124)"_json;
    DBusValueVariant v = double(-123.0);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, intEqDouble)
{
    nlohmann::json j = R"(-11)"_json;
    DBusValueVariant v = double(-11.0);
    EXPECT_TRUE(matchProbe(j, v));
}

TEST(MatchProbe, intNeqDoubleRound)
{
    nlohmann::json j = R"(-11)"_json;
    DBusValueVariant v = double(-11.7);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, intNeqEmpty)
{
    nlohmann::json j = R"(-11)"_json;
    DBusValueVariant v;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, intNeqArray)
{
    nlohmann::json j = R"(-11)"_json;
    DBusValueVariant v = std::vector<uint8_t>{11};
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, doubleNeqString)
{
    nlohmann::json j = R"(0.0)"_json;
    DBusValueVariant v = "0.0"s;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, doubleNeqFalse)
{
    nlohmann::json j = R"(0.0)"_json;
    DBusValueVariant v = false;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, doubleNeqTrue)
{
    nlohmann::json j = R"(1.0)"_json;
    DBusValueVariant v = true;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, doubleEqInt32)
{
    nlohmann::json j = R"(-124.0)"_json;
    DBusValueVariant v = int32_t(-124);
    EXPECT_TRUE(matchProbe(j, v));
}

TEST(MatchProbe, doubleNeqInt32)
{
    nlohmann::json j = R"(-124.0)"_json;
    DBusValueVariant v = int32_t(-123);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, doubleRoundNeqInt)
{
    nlohmann::json j = R"(124.7)"_json;
    DBusValueVariant v = int32_t(124);
    EXPECT_FALSE(matchProbe(j, v));
}
TEST(MatchProbe, doubleEqDouble)
{
    nlohmann::json j = R"(-124.2)"_json;
    DBusValueVariant v = double(-124.2);
    EXPECT_TRUE(matchProbe(j, v));
}

TEST(MatchProbe, doubleNeqDouble)
{
    nlohmann::json j = R"(-124.3)"_json;
    DBusValueVariant v = double(-124.2);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, doubleNeqEmpty)
{
    nlohmann::json j = R"(-11.0)"_json;
    DBusValueVariant v;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, doubleNeqArray)
{
    nlohmann::json j = R"(-11.2)"_json;
    DBusValueVariant v = std::vector<uint8_t>{11};
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, arrayNeqString)
{
    nlohmann::json j = R"([1, 2])"_json;
    DBusValueVariant v = "hello"s;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, arrayNeqFalse)
{
    nlohmann::json j = R"([1, 2])"_json;
    DBusValueVariant v = false;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, arrayNeqTrue)
{
    nlohmann::json j = R"([1, 2])"_json;
    DBusValueVariant v = true;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, arrayNeqUint8)
{
    nlohmann::json j = R"([1, 2])"_json;
    DBusValueVariant v = uint8_t(1);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, arrayNeqInt32)
{
    nlohmann::json j = R"([1, 2])"_json;
    DBusValueVariant v = int32_t(-1);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, arrayNeqDouble)
{
    nlohmann::json j = R"([1, 2])"_json;
    DBusValueVariant v = double(1.1);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, arrayEqArray)
{
    nlohmann::json j = R"([1, 2])"_json;
    DBusValueVariant v = std::vector<uint8_t>{1, 2};
    EXPECT_TRUE(matchProbe(j, v));
}

TEST(MatchProbe, arrayNeqArrayDiffSize1)
{
    nlohmann::json j = R"([1, 2, 3])"_json;
    DBusValueVariant v = std::vector<uint8_t>{1, 2};
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, arrayNeqArrayDiffSize2)
{
    nlohmann::json j = R"([1, 2])"_json;
    DBusValueVariant v = std::vector<uint8_t>{1, 2, 3};
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, emptyArrayEqEmptyArray)
{
    nlohmann::json j = R"([])"_json;
    DBusValueVariant v = std::vector<uint8_t>{};
    EXPECT_TRUE(matchProbe(j, v));
}

TEST(MatchProbe, emptyArrayNeqArray)
{
    nlohmann::json j = R"([])"_json;
    DBusValueVariant v = std::vector<uint8_t>{1};
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, arrayNeqEmptyArray)
{
    nlohmann::json j = R"([1])"_json;
    DBusValueVariant v = std::vector<uint8_t>{};
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, objNeqString)
{
    nlohmann::json j = R"({"foo": "bar"})"_json;
    DBusValueVariant v = "hello"s;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, objNeqFalse)
{
    nlohmann::json j = R"({"foo": "bar"})"_json;
    DBusValueVariant v = false;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, objNeqTrue)
{
    nlohmann::json j = R"({"foo": "bar"})"_json;
    DBusValueVariant v = true;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, objNeqUint8)
{
    nlohmann::json j = R"({"foo": "bar"})"_json;
    DBusValueVariant v = uint8_t(1);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, objNeqInt32)
{
    nlohmann::json j = R"({"foo": "bar"})"_json;
    DBusValueVariant v = int32_t(-1);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, objNeqDouble)
{
    nlohmann::json j = R"({"foo": "bar"})"_json;
    DBusValueVariant v = double(1.1);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, objNeqArray)
{
    nlohmann::json j = R"({"foo": "bar"})"_json;
    DBusValueVariant v = std::vector<uint8_t>{1, 2};
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, nullNeqString)
{
    nlohmann::json j = R"(null)"_json;
    DBusValueVariant v = "hello"s;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, nullNeqFalse)
{
    nlohmann::json j = R"(null)"_json;
    DBusValueVariant v = false;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, nullNeqTrue)
{
    nlohmann::json j = R"(null)"_json;
    DBusValueVariant v = true;
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, nullNeqUint8)
{
    nlohmann::json j = R"(null)"_json;
    DBusValueVariant v = uint8_t(1);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, nullNeqInt32)
{
    nlohmann::json j = R"(null)"_json;
    DBusValueVariant v = int32_t(-1);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, nullNeqDouble)
{
    nlohmann::json j = R"(null)"_json;
    DBusValueVariant v = double(1.1);
    EXPECT_FALSE(matchProbe(j, v));
}

TEST(MatchProbe, nullNeqArray)
{
    nlohmann::json j = R"(null)"_json;
    DBusValueVariant v = std::vector<uint8_t>{};
    EXPECT_FALSE(matchProbe(j, v));
}

// Nvidia Added Code Start
TEST(ResolveArrayElementType, uintEqUint)
{
    nlohmann::json j = R"([0, 0, 0, 1, 5])"_json;
    auto result = resolveArrayElementType(j);
    if (!result.has_value())
    {
        FAIL() << "expected number_unsigned";
    }
    EXPECT_EQ(*result, nlohmann::json::value_t::number_unsigned);
}

TEST(ResolveArrayElementType, intEqInt)
{
    nlohmann::json j = R"([-1, -2, -3])"_json;
    auto result = resolveArrayElementType(j);
    if (!result.has_value())
    {
        FAIL() << "expected number_integer";
    }
    EXPECT_EQ(*result, nlohmann::json::value_t::number_integer);
}

TEST(ResolveArrayElementType, intFirstUintLastEqInt)
{
    nlohmann::json j = R"([-1, -1, -1, -1, 2])"_json;
    auto result = resolveArrayElementType(j);
    if (!result.has_value())
    {
        FAIL() << "expected number_integer";
    }
    EXPECT_EQ(*result, nlohmann::json::value_t::number_integer);
}

TEST(ResolveArrayElementType, uintFirstIntMiddleEqInt)
{
    nlohmann::json j = R"([0, 0, 0, -1, 5])"_json;
    auto result = resolveArrayElementType(j);
    if (!result.has_value())
    {
        FAIL() << "expected number_integer";
    }
    EXPECT_EQ(*result, nlohmann::json::value_t::number_integer);
}

TEST(ResolveArrayElementType, mixedIntUintSparseEqInt)
{
    nlohmann::json j = R"([-1, -1, -1, 1, 5])"_json;
    auto result = resolveArrayElementType(j);
    if (!result.has_value())
    {
        FAIL() << "expected number_integer";
    }
    EXPECT_EQ(*result, nlohmann::json::value_t::number_integer);
}

TEST(ResolveArrayElementType, stringEqString)
{
    nlohmann::json j = R"(["foo", "bar"])"_json;
    auto result = resolveArrayElementType(j);
    if (!result.has_value())
    {
        FAIL() << "expected string";
    }
    EXPECT_EQ(*result, nlohmann::json::value_t::string);
}

TEST(ResolveArrayElementType, boolEqBool)
{
    nlohmann::json j = R"([true, false, true])"_json;
    auto result = resolveArrayElementType(j);
    if (!result.has_value())
    {
        FAIL() << "expected boolean";
    }
    EXPECT_EQ(*result, nlohmann::json::value_t::boolean);
}

TEST(ResolveArrayElementType, stringNeqUint)
{
    nlohmann::json j = R"(["foo", 1])"_json;
    auto result = resolveArrayElementType(j);
    EXPECT_FALSE(result.has_value());
}

TEST(ResolveArrayElementType, boolNeqUint)
{
    nlohmann::json j = R"([true, 1])"_json;
    auto result = resolveArrayElementType(j);
    EXPECT_FALSE(result.has_value());
}

TEST(ResolveArrayElementType, uintNeqString)
{
    nlohmann::json j = R"([1, "foo"])"_json;
    auto result = resolveArrayElementType(j);
    EXPECT_FALSE(result.has_value());
}

TEST(ResolveArrayElementType, emptyNeqAny)
{
    nlohmann::json j = R"([])"_json;
    auto result = resolveArrayElementType(j);
    EXPECT_FALSE(result.has_value());
}

TEST(ResolveArrayElementType, singleIntEqInt)
{
    nlohmann::json j = R"([-1])"_json;
    auto result = resolveArrayElementType(j);
    if (!result.has_value())
    {
        FAIL() << "expected number_integer";
    }
    EXPECT_EQ(*result, nlohmann::json::value_t::number_integer);
}

TEST(ResolveArrayElementType, singleUintEqUint)
{
    nlohmann::json j = R"([42])"_json;
    auto result = resolveArrayElementType(j);
    if (!result.has_value())
    {
        FAIL() << "expected number_unsigned";
    }
    EXPECT_EQ(*result, nlohmann::json::value_t::number_unsigned);
}
// Nvidia Added Code End

TEST(BuildInventorySystemPath, noAdjustment)
{
    std::string boardName = "Tyan S8030";
    auto path = em_utils::buildInventorySystemPath(boardName, "Board");

    const auto expect = sdbusplus::object_path(
        "/xyz/openbmc_project/inventory/system/board/Tyan_S8030");

    EXPECT_EQ(expect, path);
}

TEST(BuildInventorySystemPath, needsSanitize)
{
    std::string name = "MBX 1.60";
    auto path = em_utils::buildInventorySystemPath(name, "Chassis");

    const auto expect = sdbusplus::object_path(
        "/xyz/openbmc_project/inventory/system/chassis/MBX_1_60");

    EXPECT_EQ(expect, path);
}

TEST(BuildInventorySystemPath, needsSanitizeUnderscores)
{
    std::string name = "Mt.Mitchell_Motherboard";
    auto path = em_utils::buildInventorySystemPath(name, "Board");

    const auto expect = sdbusplus::object_path(
        "/xyz/openbmc_project/inventory/system/board/Mt_Mitchell_Motherboard");

    EXPECT_EQ(expect, path);
}

TEST(TemplateCharReplace, longestNameFirst)
{
    nlohmann::json j = {{"eid", "$BridgeEID"},
                        {"name", "$Bridge"},
                        {"both", "x_$Bridge_$BridgeEID"},
                        {"port", "$BridgePort"}};
    DBusInterface data;
    data["Bridge"] = std::string("HGX_GPU_SMA_1");
    data["BridgeEID"] = static_cast<uint64_t>(20);
    data["BridgePort"] = std::string("1.2.1");

    em_utils::templateCharReplace(j, data, 0);

    EXPECT_EQ(nlohmann::json(20), j["eid"]);
    EXPECT_EQ("HGX_GPU_SMA_1", j["name"]);
    EXPECT_EQ("x_HGX_GPU_SMA_1_20", j["both"]);
    EXPECT_EQ("1.2.1", j["port"]);
}

TEST(TemplateCharReplace, longestNameFirstAcrossInterfaces)
{
    // The shorter name is on the interface that is visited first.
    nlohmann::json j = {{"foo", "$Bridge_$BridgeEID"}};
    DBusObject object;
    object["a.NvDevice.Transport"]["Bridge"] = std::string("SMA");
    object["b.NvDevice.Transport"]["BridgeEID"] = static_cast<uint64_t>(20);

    em_utils::templateCharReplace(j, object, 0);

    EXPECT_EQ("SMA_20", j["foo"]);
}

TEST(TemplateCharReplace, repeatedNameKeepsTheFirstInterface)
{
    nlohmann::json j = {{"foo", "$Name"}};
    DBusObject object;
    object["a"]["Name"] = std::string("first");
    object["b"]["Name"] = std::string("second");

    em_utils::templateCharReplace(j, object, 0);

    EXPECT_EQ("first", j["foo"]);
}

TEST(TemplateCharReplace, platformVariableInAName)
{
    nlohmann::json j = {{"foo", "$Platform.NamePrefixFW_GPU_$Instance"}};
    DBusObject object;
    object["xyz.openbmc_project.Configuration.NvDevice"]["Instance"] =
        static_cast<uint64_t>(2);
    object["Platform"]["Platform.NamePrefix"] = std::string("HGX_");

    em_utils::templateCharReplace(j, object, 0);

    EXPECT_EQ("HGX_FW_GPU_2", j["foo"]);
}

TEST(PlatformTemplateVariables, scalarsOfThePlatformRecord)
{
    nlohmann::json platform = nlohmann::json::object();
    platform["Name"] = "Platform A";
    platform["Type"] = "Platform";
    platform["Probe"] = "TRUE";
    platform["NamePrefix"] = "HGX_";
    platform["Limit"] = 5U;
    platform["Enabled"] = true;
    platform["PlatformExposes"] = nlohmann::json::array();
    nlohmann::json other = nlohmann::json::object();
    other["Name"] = "HGX_GPU_0";
    other["Type"] = "Component";
    other["NamePrefix"] = "ignored";
    nlohmann::json config = nlohmann::json::object();
    config["123"] = platform;
    config["456"] = other;

    const DBusInterface variables = em_utils::platformTemplateVariables(config);

    EXPECT_EQ(3U, variables.size());
    EXPECT_EQ("HGX_",
              std::get<std::string>(variables.at("Platform.NamePrefix")));
    EXPECT_EQ(5U, std::get<uint64_t>(variables.at("Platform.Limit")));
    EXPECT_TRUE(std::get<bool>(variables.at("Platform.Enabled")));
    EXPECT_FALSE(variables.contains("Platform.PlatformExposes"));
    EXPECT_FALSE(variables.contains("Platform.Name"));
}

TEST(PlatformTemplateVariables, noPlatformRecord)
{
    nlohmann::json chassis = nlohmann::json::object();
    chassis["Name"] = "a";
    chassis["Type"] = "Chassis";
    nlohmann::json config = nlohmann::json::object();
    config["1"] = chassis;

    EXPECT_TRUE(em_utils::platformTemplateVariables(config).empty());
}

TEST(TemplateCharReplace, replaceObjectKey)
{
    nlohmann::json j = {{"Map", {{"$Name_Temp_0", 17}, {"Port_0", 200}}}};
    DBusInterface data;
    data["Name"] = std::string("GPU_0");

    em_utils::templateCharReplace(j, data, 0);

    EXPECT_EQ(17, j["Map"]["GPU_0_Temp_0"]);
    EXPECT_EQ(200, j["Map"]["Port_0"]);
    EXPECT_EQ(2U, j["Map"].size());
}

TEST(TemplateCharReplace, replaceObjectKeyLongestNameFirst)
{
    nlohmann::json j = {{"Map", {{"$BridgeEID", 1}}}};
    DBusInterface data;
    data["Bridge"] = std::string("wrong");
    data["BridgeEID"] = std::string("right");

    em_utils::templateCharReplace(j, data, 0);

    EXPECT_TRUE(j["Map"].contains("right"));
    EXPECT_FALSE(j["Map"].contains("wrong"));
}

TEST(HandleLeftOverTemplateVars, skipsMapEntryWithMissingValueVariable)
{
    nlohmann::json j = {{"Map", {{"a", 1}, {"b", "$Missing"}}}};

    em_utils::handleLeftOverTemplateVars(j);

    EXPECT_EQ(1U, j["Map"].size());
    EXPECT_EQ(1, j["Map"]["a"]);
}

TEST(HandleLeftOverTemplateVars, skipsMapEntryWithMissingKeyVariable)
{
    nlohmann::json j = {{"Map", {{"$Missing_Temp_0", 17}, {"ok", 2}}}};

    em_utils::handleLeftOverTemplateVars(j);

    EXPECT_EQ(1U, j["Map"].size());
    EXPECT_EQ(2, j["Map"]["ok"]);
}

TEST(HandleLeftOverTemplateVars, skipsPartialStringValue)
{
    nlohmann::json j = {{"Item", {{"Prefix", "HGX_$Missing"}, {"Port", 1}}}};

    em_utils::handleLeftOverTemplateVars(j);

    EXPECT_FALSE(j["Item"].contains("Prefix"));
    EXPECT_EQ(1, j["Item"]["Port"]);
}

TEST(HandleLeftOverTemplateVars, skipsPropertyOfItemOnly)
{
    nlohmann::json j = {{"Type", "MCTPUSBDevice"},
                        {"Port", "1.2"},
                        {"IgnoreEIDs", "$IgnoreEIDs"}};

    em_utils::handleLeftOverTemplateVars(j);

    EXPECT_FALSE(j.contains("IgnoreEIDs"));
    EXPECT_EQ("1.2", j["Port"]);
    EXPECT_EQ("MCTPUSBDevice", j["Type"]);
}

TEST(HandleLeftOverTemplateVars, dropsMapEmptiedBySkipping)
{
    nlohmann::json j = {{"Type", "PLDMDevice"},
                        {"SensorAuxNames", {{"$Name_Temp_0", "$TempSensorId"}}},
                        {"Other", {{"x", {{"y", "$Missing"}}}}}};

    em_utils::handleLeftOverTemplateVars(j);

    EXPECT_FALSE(j.contains("SensorAuxNames"));
    EXPECT_FALSE(j.contains("Other"));
    EXPECT_EQ("PLDMDevice", j["Type"]);
}

TEST(HandleLeftOverTemplateVars, keepsMapThatWasAlreadyEmpty)
{
    nlohmann::json j = {{"ParameterOverrides", nlohmann::json::object()},
                        {"Disable", nlohmann::json::array()}};

    em_utils::handleLeftOverTemplateVars(j);

    EXPECT_TRUE(j.contains("ParameterOverrides"));
    EXPECT_TRUE(j.contains("Disable"));
}

TEST(HandleLeftOverTemplateVars, skipsArrayElement)
{
    nlohmann::json j = {{"List", {"a", "$Missing", "b"}}};

    em_utils::handleLeftOverTemplateVars(j);

    ASSERT_EQ(2U, j["List"].size());
    EXPECT_EQ("a", j["List"][0]);
    EXPECT_EQ("b", j["List"][1]);
}

TEST(HandleLeftOverTemplateVars, dropsArrayEmptiedBySkipping)
{
    nlohmann::json j = {{"List", {"$Missing", "$Other"}}, {"Keep", 1}};

    em_utils::handleLeftOverTemplateVars(j);

    EXPECT_FALSE(j.contains("List"));
    EXPECT_EQ(1, j["Keep"]);
}

TEST(HandleLeftOverTemplateVars, nameTypeAndProbeKeepTheOldBehavior)
{
    nlohmann::json j = {{"Name", "$Missing"},
                        {"Type", "$Missing2"},
                        {"Probe", "iface({'Kind': '^a$'}) $Missing3"}};

    em_utils::handleLeftOverTemplateVars(j);

    ASSERT_TRUE(j.contains("Name"));
    ASSERT_TRUE(j.contains("Type"));
    ASSERT_TRUE(j.contains("Probe"));
    EXPECT_EQ("", j["Name"]);
    EXPECT_EQ("", j["Type"]);
}

TEST(HandleLeftOverTemplateVars, dollarWithoutVariableNameIsNotAVariable)
{
    nlohmann::json j = {{"Regex", "^abc$"}, {"Price", "5 $ each"}};

    em_utils::handleLeftOverTemplateVars(j);

    EXPECT_EQ("^abc$", j["Regex"]);
    EXPECT_EQ("5 $ each", j["Price"]);
}

TEST(HandleLeftOverTemplateVars, resolvedValuesAreKept)
{
    nlohmann::json j = {{"Map", {{"GPU_0_Temp_0", 17}}}, {"List", {"a", "b"}}};
    const nlohmann::json before = j;

    em_utils::handleLeftOverTemplateVars(j);

    EXPECT_EQ(before, j);
}

// A FRU without an asset tag leaves $PRODUCT_ASSET_TAG unresolved; the
// AssetTag interface must keep its property (bmcweb reads it by name).
TEST(HandleLeftOverRecordTemplateVars, interfaceStringPropertyIsKept)
{
    nlohmann::json::object_t record = {
        {"xyz.openbmc_project.Inventory.Decorator.AssetTag",
         {{"AssetTag", "$PRODUCT_ASSET_TAG"}}},
        {"xyz.openbmc_project.Inventory.Decorator.LocationContext",
         {{"LocationContext", "HGX_Chassis_0/$Missing"}}}};

    em_utils::handleLeftOverRecordTemplateVars(record);

    const nlohmann::json expected = {
        {"xyz.openbmc_project.Inventory.Decorator.AssetTag",
         {{"AssetTag", ""}}},
        {"xyz.openbmc_project.Inventory.Decorator.LocationContext",
         {{"LocationContext", "HGX_Chassis_0/"}}}};
    EXPECT_EQ(expected, nlohmann::json(record));
}

TEST(HandleLeftOverRecordTemplateVars, interfaceMapsAndArraysSkipEntries)
{
    nlohmann::json::object_t record = {
        {"xyz.openbmc_project.Some.Interface",
         {{"List", {"a", "$Missing"}},
          {"Map", {{"$Missing_Key", 1}, {"k", 2}}},
          {"Gone", {"$Missing"}},
          {"$MissingProperty", "x"},
          {"Kept", "y"}}}};

    em_utils::handleLeftOverRecordTemplateVars(record);

    const nlohmann::json expected = {
        {"xyz.openbmc_project.Some.Interface",
         {{"List", {"a"}}, {"Map", {{"k", 2}}}, {"Kept", "y"}}}};
    EXPECT_EQ(expected, nlohmann::json(record));
}

// An interface emptied by skipping is removed; one that the configuration
// writes empty (a marker interface such as Item.Board) is kept.
TEST(HandleLeftOverRecordTemplateVars, interfaceEmptiedBySkippingIsRemoved)
{
    nlohmann::json::object_t record = {
        {"xyz.openbmc_project.Some.Interface", {{"List", {"$Missing"}}}},
        {"xyz.openbmc_project.Inventory.Item.Board", nlohmann::json::object()}};

    em_utils::handleLeftOverRecordTemplateVars(record);

    const nlohmann::json expected = {
        {"xyz.openbmc_project.Inventory.Item.Board", nlohmann::json::object()}};
    EXPECT_EQ(expected, nlohmann::json(record));
}

TEST(HandleLeftOverRecordTemplateVars, associationsSkipUnresolvedTargets)
{
    nlohmann::json::object_t record = {
        {"Associations",
         {{"parent_chassis", "$Platform.SmmParent"},
          {"host_management_network_access",
           "/xyz/openbmc_project/control/host0/HostManagementNetworkAccess"}}}};

    em_utils::handleLeftOverRecordTemplateVars(record);

    const nlohmann::json expected = {
        {"Associations",
         {{"host_management_network_access",
           "/xyz/openbmc_project/control/host0/HostManagementNetworkAccess"}}}};
    EXPECT_EQ(expected, nlohmann::json(record));
}

TEST(HandleLeftOverRecordTemplateVars, associationsEmptiedBySkippingAreRemoved)
{
    nlohmann::json::object_t emptied = {
        {"Associations", {{"parent_chassis", "$Platform.SmmParent"}}}};
    nlohmann::json::object_t writtenEmpty = {
        {"Associations", nlohmann::json::object()}};

    em_utils::handleLeftOverRecordTemplateVars(emptied);
    em_utils::handleLeftOverRecordTemplateVars(writtenEmpty);

    EXPECT_TRUE(emptied.empty());
    EXPECT_EQ(nlohmann::json({{"Associations", nlohmann::json::object()}}),
              nlohmann::json(writtenEmpty));
}

TEST(HandleLeftOverRecordTemplateVars, recordStringIsStripped)
{
    nlohmann::json::object_t record = {{"Type", "Board$Missing"},
                                       {"Kind", "$Missing"}};

    em_utils::handleLeftOverRecordTemplateVars(record);

    EXPECT_EQ(nlohmann::json({{"Type", "Board"}, {"Kind", ""}}),
              nlohmann::json(record));
}

// Name is substituted on its own, Probe has no variables and the Exposes
// items are handled later, one by one.
TEST(HandleLeftOverRecordTemplateVars, nameProbeAndExposesAreNotTouched)
{
    nlohmann::json::object_t record = {
        {"Name", "$Missing"},
        {"Probe", "iface({'Kind': '^a$'}) $Missing"},
        {"Exposes",
         {{{"IgnoreEIDs", "$IgnoreEIDs"}, {"Map", {{"$Missing", 1}}}}}}};
    const nlohmann::json before = record;

    em_utils::handleLeftOverRecordTemplateVars(record);

    EXPECT_EQ(before, nlohmann::json(record));
}

TEST(JsonObjectToDict, scalars)
{
    // Parsed, as configurations are: a positive number is unsigned.
    nlohmann::json j = nlohmann::json::parse(
        R"({"Enabled": false, "Value": "GPU_0", "Count": 4, "Offset": -1,
            "Scale": 0.5})");

    auto dict = dbus_interface::jsonObjectToDict(j);

    if (!dict)
    {
        FAIL() << "jsonObjectToDict returned no dictionary";
    }
    EXPECT_EQ(false, std::get<bool>(dict->at("Enabled")));
    EXPECT_EQ("GPU_0", std::get<std::string>(dict->at("Value")));
    EXPECT_EQ(4U, std::get<uint64_t>(dict->at("Count")));
    EXPECT_EQ(-1, std::get<int64_t>(dict->at("Offset")));
    EXPECT_EQ(0.5, std::get<double>(dict->at("Scale")));
}

TEST(JsonObjectToDict, arrays)
{
    nlohmann::json j = nlohmann::json::parse(
        R"({"Bitfield": [255, 255, 223, 15], "Signed": [1, -2],
            "Names": ["a", "b"], "Flags": [true, false], "Empty": []})");

    auto dict = dbus_interface::jsonObjectToDict(j);

    if (!dict)
    {
        FAIL() << "jsonObjectToDict returned no dictionary";
    }
    EXPECT_EQ((std::vector<uint64_t>{255, 255, 223, 15}),
              std::get<std::vector<uint64_t>>(dict->at("Bitfield")));
    EXPECT_EQ((std::vector<int64_t>{1, -2}),
              std::get<std::vector<int64_t>>(dict->at("Signed")));
    EXPECT_EQ((std::vector<std::string>{"a", "b"}),
              std::get<std::vector<std::string>>(dict->at("Names")));
    EXPECT_EQ((std::vector<uint8_t>{1, 0}),
              std::get<std::vector<uint8_t>>(dict->at("Flags")));
    EXPECT_FALSE(dict->contains("Empty"));
}

TEST(JsonObjectToDict, emptyObject)
{
    auto dict = dbus_interface::jsonObjectToDict(nlohmann::json::object());

    if (!dict)
    {
        FAIL() << "jsonObjectToDict returned no dictionary";
    }
    EXPECT_TRUE(dict->empty());
}

TEST(JsonObjectToDict, rejectsNestedObject)
{
    nlohmann::json j = {{"Value", {{"Inner", 1}}}};

    EXPECT_FALSE(dbus_interface::jsonObjectToDict(j));
}

TEST(JsonObjectToDict, rejectsMixedArray)
{
    nlohmann::json j = {{"Value", {1, "a"}}};

    EXPECT_FALSE(dbus_interface::jsonObjectToDict(j));
}

TEST(JsonObjectToDict, rejectsNonObject)
{
    EXPECT_FALSE(dbus_interface::jsonObjectToDict(nlohmann::json::array()));
}
