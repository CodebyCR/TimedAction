//
// Created by Christoph Rohde on 27.12.26.
//

#include <chrono>
#include <stdexcept>
#include <string>
#include <vector>

#include "../../TimedActionLib/Cron/TimeZoneLiterals.hpp"
#include <gtest/gtest.h>

using namespace TimedAction;
using namespace TimedAction::TimeZoneLiterals;
using namespace std::chrono_literals;


static auto name_of(Cron const& cron) -> std::string {
    return cron.get_time_zone().value().get_name();
}

TEST(TimeZoneLiteralsTest, NAMES) {
    EXPECT_EQ(name_of("0 0 9 * * * *"_UTC), "UTC");
    EXPECT_EQ(name_of("0 0 9 * * * *"_DE), "Europe/Berlin");
    EXPECT_EQ(name_of("0 0 9 * * * *"_IN), "Asia/Kolkata");
    EXPECT_EQ(name_of("0 0 9 * * * *"_CN), "Asia/Shanghai");
    EXPECT_EQ(name_of("0 0 9 * * * *"_US_CT), "America/Chicago");
    EXPECT_EQ(name_of("0 0 9 * * * *"_CA_BC), "America/Vancouver");
}

TEST(TimeZoneLiteralsTest, EXECUTION_TIME) {
    const auto cron = "0 0 9 * * MON-FRI *"_US_ET;
    EXPECT_EQ(cron.to_string(), "0 0 9 * * MON-FRI *");
    /// Winter and summer
    const auto winter = std::chrono::sys_days{std::chrono::year{2'027} / 1 / 4};
    const auto summer = std::chrono::sys_days{std::chrono::year{2'027} / 7 / 5};
    EXPECT_EQ(cron.next_execution_after(std::chrono::system_clock::time_point(winter)), winter + 14h);
    EXPECT_EQ(cron.next_execution_after(std::chrono::system_clock::time_point(summer)), summer + 13h);
}

TEST(TimeZoneLiteralsTest, INVALID) {
    EXPECT_THROW(static_cast<void>("0 0 25 * * * *"_DE), std::invalid_argument);
}

/// Each time zone has to be known on all platforms, otherwise the literal throws an exception.
TEST(TimeZoneLiteralsTest, ALL) {
    const auto crons = std::vector<Cron>{
            "0 0 12 * * * *"_UTC, "0 0 12 * * * *"_AD, "0 0 12 * * * *"_AE, "0 0 12 * * * *"_AF, "0 0 12 * * * *"_AG, "0 0 12 * * * *"_AI,
            "0 0 12 * * * *"_AL, "0 0 12 * * * *"_AM, "0 0 12 * * * *"_AO, "0 0 12 * * * *"_AR, "0 0 12 * * * *"_AS, "0 0 12 * * * *"_AT,
            "0 0 12 * * * *"_AW, "0 0 12 * * * *"_AX, "0 0 12 * * * *"_AZ, "0 0 12 * * * *"_BA, "0 0 12 * * * *"_BB, "0 0 12 * * * *"_BD,
            "0 0 12 * * * *"_BE, "0 0 12 * * * *"_BF, "0 0 12 * * * *"_BG, "0 0 12 * * * *"_BH, "0 0 12 * * * *"_BI, "0 0 12 * * * *"_BJ,
            "0 0 12 * * * *"_BL, "0 0 12 * * * *"_BM, "0 0 12 * * * *"_BN, "0 0 12 * * * *"_BO, "0 0 12 * * * *"_BQ, "0 0 12 * * * *"_BS,
            "0 0 12 * * * *"_BT, "0 0 12 * * * *"_BW, "0 0 12 * * * *"_BY, "0 0 12 * * * *"_BZ, "0 0 12 * * * *"_CC, "0 0 12 * * * *"_CF,
            "0 0 12 * * * *"_CG, "0 0 12 * * * *"_CH, "0 0 12 * * * *"_CI, "0 0 12 * * * *"_CK, "0 0 12 * * * *"_CM, "0 0 12 * * * *"_CN,
            "0 0 12 * * * *"_CO, "0 0 12 * * * *"_CR, "0 0 12 * * * *"_CU, "0 0 12 * * * *"_CV, "0 0 12 * * * *"_CW, "0 0 12 * * * *"_CX,
            "0 0 12 * * * *"_CY, "0 0 12 * * * *"_CZ, "0 0 12 * * * *"_DE, "0 0 12 * * * *"_DJ, "0 0 12 * * * *"_DK, "0 0 12 * * * *"_DM,
            "0 0 12 * * * *"_DO, "0 0 12 * * * *"_DZ, "0 0 12 * * * *"_EC, "0 0 12 * * * *"_EE, "0 0 12 * * * *"_EG, "0 0 12 * * * *"_EH,
            "0 0 12 * * * *"_ER, "0 0 12 * * * *"_ES, "0 0 12 * * * *"_ET, "0 0 12 * * * *"_FI, "0 0 12 * * * *"_FJ, "0 0 12 * * * *"_FK,
            "0 0 12 * * * *"_FO, "0 0 12 * * * *"_FR, "0 0 12 * * * *"_GA, "0 0 12 * * * *"_GB, "0 0 12 * * * *"_GD, "0 0 12 * * * *"_GE,
            "0 0 12 * * * *"_GF, "0 0 12 * * * *"_GG, "0 0 12 * * * *"_GH, "0 0 12 * * * *"_GI, "0 0 12 * * * *"_GM, "0 0 12 * * * *"_GN,
            "0 0 12 * * * *"_GP, "0 0 12 * * * *"_GQ, "0 0 12 * * * *"_GR, "0 0 12 * * * *"_GS, "0 0 12 * * * *"_GT, "0 0 12 * * * *"_GU,
            "0 0 12 * * * *"_GW, "0 0 12 * * * *"_GY, "0 0 12 * * * *"_HK, "0 0 12 * * * *"_HN, "0 0 12 * * * *"_HR, "0 0 12 * * * *"_HT,
            "0 0 12 * * * *"_HU, "0 0 12 * * * *"_IE, "0 0 12 * * * *"_IL, "0 0 12 * * * *"_IM, "0 0 12 * * * *"_IN, "0 0 12 * * * *"_IO,
            "0 0 12 * * * *"_IQ, "0 0 12 * * * *"_IR, "0 0 12 * * * *"_IS, "0 0 12 * * * *"_IT, "0 0 12 * * * *"_JE, "0 0 12 * * * *"_JM,
            "0 0 12 * * * *"_JO, "0 0 12 * * * *"_JP, "0 0 12 * * * *"_KE, "0 0 12 * * * *"_KG, "0 0 12 * * * *"_KH, "0 0 12 * * * *"_KM,
            "0 0 12 * * * *"_KN, "0 0 12 * * * *"_KP, "0 0 12 * * * *"_KR, "0 0 12 * * * *"_KW, "0 0 12 * * * *"_KY, "0 0 12 * * * *"_KZ,
            "0 0 12 * * * *"_LA, "0 0 12 * * * *"_LB, "0 0 12 * * * *"_LC, "0 0 12 * * * *"_LI, "0 0 12 * * * *"_LK, "0 0 12 * * * *"_LR,
            "0 0 12 * * * *"_LS, "0 0 12 * * * *"_LT, "0 0 12 * * * *"_LU, "0 0 12 * * * *"_LV, "0 0 12 * * * *"_LY, "0 0 12 * * * *"_MA,
            "0 0 12 * * * *"_MC, "0 0 12 * * * *"_MD, "0 0 12 * * * *"_ME, "0 0 12 * * * *"_MF, "0 0 12 * * * *"_MG, "0 0 12 * * * *"_MK,
            "0 0 12 * * * *"_ML, "0 0 12 * * * *"_MM, "0 0 12 * * * *"_MO, "0 0 12 * * * *"_MP, "0 0 12 * * * *"_MQ, "0 0 12 * * * *"_MR,
            "0 0 12 * * * *"_MS, "0 0 12 * * * *"_MT, "0 0 12 * * * *"_MU, "0 0 12 * * * *"_MV, "0 0 12 * * * *"_MW, "0 0 12 * * * *"_MY,
            "0 0 12 * * * *"_MZ, "0 0 12 * * * *"_NA, "0 0 12 * * * *"_NC, "0 0 12 * * * *"_NE, "0 0 12 * * * *"_NF, "0 0 12 * * * *"_NG,
            "0 0 12 * * * *"_NI, "0 0 12 * * * *"_NL, "0 0 12 * * * *"_NO, "0 0 12 * * * *"_NP, "0 0 12 * * * *"_NR, "0 0 12 * * * *"_NU,
            "0 0 12 * * * *"_NZ, "0 0 12 * * * *"_OM, "0 0 12 * * * *"_PA, "0 0 12 * * * *"_PE, "0 0 12 * * * *"_PH, "0 0 12 * * * *"_PK,
            "0 0 12 * * * *"_PL, "0 0 12 * * * *"_PM, "0 0 12 * * * *"_PN, "0 0 12 * * * *"_PR, "0 0 12 * * * *"_PT, "0 0 12 * * * *"_PW,
            "0 0 12 * * * *"_PY, "0 0 12 * * * *"_QA, "0 0 12 * * * *"_RE, "0 0 12 * * * *"_RO, "0 0 12 * * * *"_RS, "0 0 12 * * * *"_RW,
            "0 0 12 * * * *"_SA, "0 0 12 * * * *"_SB, "0 0 12 * * * *"_SC, "0 0 12 * * * *"_SD, "0 0 12 * * * *"_SE, "0 0 12 * * * *"_SG,
            "0 0 12 * * * *"_SH, "0 0 12 * * * *"_SI, "0 0 12 * * * *"_SJ, "0 0 12 * * * *"_SK, "0 0 12 * * * *"_SL, "0 0 12 * * * *"_SM,
            "0 0 12 * * * *"_SN, "0 0 12 * * * *"_SO, "0 0 12 * * * *"_SR, "0 0 12 * * * *"_SS, "0 0 12 * * * *"_ST, "0 0 12 * * * *"_SV,
            "0 0 12 * * * *"_SX, "0 0 12 * * * *"_SY, "0 0 12 * * * *"_SZ, "0 0 12 * * * *"_TC, "0 0 12 * * * *"_TD, "0 0 12 * * * *"_TF,
            "0 0 12 * * * *"_TG, "0 0 12 * * * *"_TH, "0 0 12 * * * *"_TJ, "0 0 12 * * * *"_TK, "0 0 12 * * * *"_TL, "0 0 12 * * * *"_TM,
            "0 0 12 * * * *"_TN, "0 0 12 * * * *"_TO, "0 0 12 * * * *"_TR, "0 0 12 * * * *"_TT, "0 0 12 * * * *"_TV, "0 0 12 * * * *"_TW,
            "0 0 12 * * * *"_TZ, "0 0 12 * * * *"_UA, "0 0 12 * * * *"_UG, "0 0 12 * * * *"_UY, "0 0 12 * * * *"_UZ, "0 0 12 * * * *"_VA,
            "0 0 12 * * * *"_VC, "0 0 12 * * * *"_VE, "0 0 12 * * * *"_VG, "0 0 12 * * * *"_VI, "0 0 12 * * * *"_VN, "0 0 12 * * * *"_VU,
            "0 0 12 * * * *"_WF, "0 0 12 * * * *"_WS, "0 0 12 * * * *"_YE, "0 0 12 * * * *"_YT, "0 0 12 * * * *"_ZA, "0 0 12 * * * *"_ZM,
            "0 0 12 * * * *"_ZW, "0 0 12 * * * *"_US_ET, "0 0 12 * * * *"_US_CT, "0 0 12 * * * *"_US_MT, "0 0 12 * * * *"_US_PT, "0 0 12 * * * *"_US_AZ,
            "0 0 12 * * * *"_US_AK, "0 0 12 * * * *"_US_HI, "0 0 12 * * * *"_CA_NL, "0 0 12 * * * *"_CA_NS, "0 0 12 * * * *"_CA_NB, "0 0 12 * * * *"_CA_QC,
            "0 0 12 * * * *"_CA_ON, "0 0 12 * * * *"_CA_MB, "0 0 12 * * * *"_CA_SK, "0 0 12 * * * *"_CA_AB, "0 0 12 * * * *"_CA_BC, "0 0 12 * * * *"_CA_YT,
            "0 0 12 * * * *"_AU_NSW, "0 0 12 * * * *"_AU_VIC, "0 0 12 * * * *"_AU_QLD, "0 0 12 * * * *"_AU_SA, "0 0 12 * * * *"_AU_WA, "0 0 12 * * * *"_AU_TAS,
            "0 0 12 * * * *"_AU_NT, "0 0 12 * * * *"_BR_SP, "0 0 12 * * * *"_BR_BA, "0 0 12 * * * *"_BR_AM, "0 0 12 * * * *"_BR_AC, "0 0 12 * * * *"_MX_CMX,
            "0 0 12 * * * *"_MX_ROO, "0 0 12 * * * *"_MX_SON, "0 0 12 * * * *"_MX_BCN, "0 0 12 * * * *"_ID_JK, "0 0 12 * * * *"_ID_BA, "0 0 12 * * * *"_ID_PA,
            "0 0 12 * * * *"_RU_KGD, "0 0 12 * * * *"_RU_MOW, "0 0 12 * * * *"_RU_SAM, "0 0 12 * * * *"_RU_SVE, "0 0 12 * * * *"_RU_OMS, "0 0 12 * * * *"_RU_NVS,
            "0 0 12 * * * *"_RU_KYA, "0 0 12 * * * *"_RU_IRK, "0 0 12 * * * *"_RU_SA, "0 0 12 * * * *"_RU_PRI, "0 0 12 * * * *"_RU_KAM, "0 0 12 * * * *"_ES_CN};
    for(auto const& cron: crons) {
        EXPECT_TRUE(cron.next_execution().has_value()) << name_of(cron);
    }
}
