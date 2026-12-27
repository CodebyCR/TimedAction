//
// Created by Christoph Rohde on 27.12.26.
//

#pragma once

#include "Cron.hpp"
#include "TimeZone.hpp"
#include <cstddef>
#include <string_view>


/// <h3>TimeZoneLiterals</h3>
/// Creates a cron with the time zone of a country, the clock changes are considered.
/// <br/>
/// Example: <code>"0 0 9 * * MON-FRI *"_DE</code> is 09:00 in Germany.
/// <ul>
///     <li>The country codes are those of ISO 3166.
///         If remote islands or small regions differ, the country code stands for the mainland.</li>
///     <li>Countries with several time zones need a region (ISO 3166-2): <code>_AU_WA</code>, <code>_CA_BC</code>.</li>
///     <li>The time zones of the USA have their common names: <code>_US_ET</code>, <code>_US_CT</code>,
///         <code>_US_MT</code> and <code>_US_PT</code>.</li>
/// </ul>
/// Use <code>Cron("...", TimeZone("..."))</code> for all others.
namespace TimeZoneLiterals {

    [[nodiscard]]
    inline auto create_cron(std::string_view const cron_string, std::string_view const time_zone) -> Cron {
        return Cron(cron_string, TimeZone(time_zone));
    }

    [[nodiscard]]
    inline auto operator""_UTC(const char* str, std::size_t size) -> Cron {    // Coordinated Universal Time
        return create_cron({str, size}, "UTC");
    }


    /// Countries

    [[nodiscard]]
    inline auto operator""_AD(const char* str, std::size_t size) -> Cron {    // Andorra
        return create_cron({str, size}, "Europe/Andorra");
    }

    [[nodiscard]]
    inline auto operator""_AE(const char* str, std::size_t size) -> Cron {    // United Arab Emirates
        return create_cron({str, size}, "Asia/Dubai");
    }

    [[nodiscard]]
    inline auto operator""_AF(const char* str, std::size_t size) -> Cron {    // Afghanistan
        return create_cron({str, size}, "Asia/Kabul");
    }

    [[nodiscard]]
    inline auto operator""_AG(const char* str, std::size_t size) -> Cron {    // Antigua & Barbuda
        return create_cron({str, size}, "America/Antigua");
    }

    [[nodiscard]]
    inline auto operator""_AI(const char* str, std::size_t size) -> Cron {    // Anguilla
        return create_cron({str, size}, "America/Anguilla");
    }

    [[nodiscard]]
    inline auto operator""_AL(const char* str, std::size_t size) -> Cron {    // Albania
        return create_cron({str, size}, "Europe/Tirane");
    }

    [[nodiscard]]
    inline auto operator""_AM(const char* str, std::size_t size) -> Cron {    // Armenia
        return create_cron({str, size}, "Asia/Yerevan");
    }

    [[nodiscard]]
    inline auto operator""_AO(const char* str, std::size_t size) -> Cron {    // Angola
        return create_cron({str, size}, "Africa/Luanda");
    }

    [[nodiscard]]
    inline auto operator""_AR(const char* str, std::size_t size) -> Cron {    // Argentina
        return create_cron({str, size}, "America/Argentina/Buenos_Aires");
    }

    [[nodiscard]]
    inline auto operator""_AS(const char* str, std::size_t size) -> Cron {    // Samoa (American)
        return create_cron({str, size}, "Pacific/Pago_Pago");
    }

    [[nodiscard]]
    inline auto operator""_AT(const char* str, std::size_t size) -> Cron {    // Austria
        return create_cron({str, size}, "Europe/Vienna");
    }

    [[nodiscard]]
    inline auto operator""_AW(const char* str, std::size_t size) -> Cron {    // Aruba
        return create_cron({str, size}, "America/Aruba");
    }

    [[nodiscard]]
    inline auto operator""_AX(const char* str, std::size_t size) -> Cron {    // Aland Islands
        return create_cron({str, size}, "Europe/Mariehamn");
    }

    [[nodiscard]]
    inline auto operator""_AZ(const char* str, std::size_t size) -> Cron {    // Azerbaijan
        return create_cron({str, size}, "Asia/Baku");
    }

    [[nodiscard]]
    inline auto operator""_BA(const char* str, std::size_t size) -> Cron {    // Bosnia & Herzegovina
        return create_cron({str, size}, "Europe/Sarajevo");
    }

    [[nodiscard]]
    inline auto operator""_BB(const char* str, std::size_t size) -> Cron {    // Barbados
        return create_cron({str, size}, "America/Barbados");
    }

    [[nodiscard]]
    inline auto operator""_BD(const char* str, std::size_t size) -> Cron {    // Bangladesh
        return create_cron({str, size}, "Asia/Dhaka");
    }

    [[nodiscard]]
    inline auto operator""_BE(const char* str, std::size_t size) -> Cron {    // Belgium
        return create_cron({str, size}, "Europe/Brussels");
    }

    [[nodiscard]]
    inline auto operator""_BF(const char* str, std::size_t size) -> Cron {    // Burkina Faso
        return create_cron({str, size}, "Africa/Ouagadougou");
    }

    [[nodiscard]]
    inline auto operator""_BG(const char* str, std::size_t size) -> Cron {    // Bulgaria
        return create_cron({str, size}, "Europe/Sofia");
    }

    [[nodiscard]]
    inline auto operator""_BH(const char* str, std::size_t size) -> Cron {    // Bahrain
        return create_cron({str, size}, "Asia/Bahrain");
    }

    [[nodiscard]]
    inline auto operator""_BI(const char* str, std::size_t size) -> Cron {    // Burundi
        return create_cron({str, size}, "Africa/Bujumbura");
    }

    [[nodiscard]]
    inline auto operator""_BJ(const char* str, std::size_t size) -> Cron {    // Benin
        return create_cron({str, size}, "Africa/Porto-Novo");
    }

    [[nodiscard]]
    inline auto operator""_BL(const char* str, std::size_t size) -> Cron {    // St Barthelemy
        return create_cron({str, size}, "America/St_Barthelemy");
    }

    [[nodiscard]]
    inline auto operator""_BM(const char* str, std::size_t size) -> Cron {    // Bermuda
        return create_cron({str, size}, "Atlantic/Bermuda");
    }

    [[nodiscard]]
    inline auto operator""_BN(const char* str, std::size_t size) -> Cron {    // Brunei
        return create_cron({str, size}, "Asia/Brunei");
    }

    [[nodiscard]]
    inline auto operator""_BO(const char* str, std::size_t size) -> Cron {    // Bolivia
        return create_cron({str, size}, "America/La_Paz");
    }

    [[nodiscard]]
    inline auto operator""_BQ(const char* str, std::size_t size) -> Cron {    // Caribbean NL
        return create_cron({str, size}, "America/Kralendijk");
    }

    [[nodiscard]]
    inline auto operator""_BS(const char* str, std::size_t size) -> Cron {    // Bahamas
        return create_cron({str, size}, "America/Nassau");
    }

    [[nodiscard]]
    inline auto operator""_BT(const char* str, std::size_t size) -> Cron {    // Bhutan
        return create_cron({str, size}, "Asia/Thimphu");
    }

    [[nodiscard]]
    inline auto operator""_BW(const char* str, std::size_t size) -> Cron {    // Botswana
        return create_cron({str, size}, "Africa/Gaborone");
    }

    [[nodiscard]]
    inline auto operator""_BY(const char* str, std::size_t size) -> Cron {    // Belarus
        return create_cron({str, size}, "Europe/Minsk");
    }

    [[nodiscard]]
    inline auto operator""_BZ(const char* str, std::size_t size) -> Cron {    // Belize
        return create_cron({str, size}, "America/Belize");
    }

    [[nodiscard]]
    inline auto operator""_CC(const char* str, std::size_t size) -> Cron {    // Cocos (Keeling) Islands
        return create_cron({str, size}, "Indian/Cocos");
    }

    [[nodiscard]]
    inline auto operator""_CF(const char* str, std::size_t size) -> Cron {    // Central African Rep.
        return create_cron({str, size}, "Africa/Bangui");
    }

    [[nodiscard]]
    inline auto operator""_CG(const char* str, std::size_t size) -> Cron {    // Congo (Rep.)
        return create_cron({str, size}, "Africa/Brazzaville");
    }

    [[nodiscard]]
    inline auto operator""_CH(const char* str, std::size_t size) -> Cron {    // Switzerland
        return create_cron({str, size}, "Europe/Zurich");
    }

    [[nodiscard]]
    inline auto operator""_CI(const char* str, std::size_t size) -> Cron {    // Cote dIvoire
        return create_cron({str, size}, "Africa/Abidjan");
    }

    [[nodiscard]]
    inline auto operator""_CK(const char* str, std::size_t size) -> Cron {    // Cook Islands
        return create_cron({str, size}, "Pacific/Rarotonga");
    }

    [[nodiscard]]
    inline auto operator""_CM(const char* str, std::size_t size) -> Cron {    // Cameroon
        return create_cron({str, size}, "Africa/Douala");
    }

    [[nodiscard]]
    inline auto operator""_CN(const char* str, std::size_t size) -> Cron {    // China
        return create_cron({str, size}, "Asia/Shanghai");
    }

    [[nodiscard]]
    inline auto operator""_CO(const char* str, std::size_t size) -> Cron {    // Colombia
        return create_cron({str, size}, "America/Bogota");
    }

    [[nodiscard]]
    inline auto operator""_CR(const char* str, std::size_t size) -> Cron {    // Costa Rica
        return create_cron({str, size}, "America/Costa_Rica");
    }

    [[nodiscard]]
    inline auto operator""_CU(const char* str, std::size_t size) -> Cron {    // Cuba
        return create_cron({str, size}, "America/Havana");
    }

    [[nodiscard]]
    inline auto operator""_CV(const char* str, std::size_t size) -> Cron {    // Cape Verde
        return create_cron({str, size}, "Atlantic/Cape_Verde");
    }

    [[nodiscard]]
    inline auto operator""_CW(const char* str, std::size_t size) -> Cron {    // Curacao
        return create_cron({str, size}, "America/Curacao");
    }

    [[nodiscard]]
    inline auto operator""_CX(const char* str, std::size_t size) -> Cron {    // Christmas Island
        return create_cron({str, size}, "Indian/Christmas");
    }

    [[nodiscard]]
    inline auto operator""_CY(const char* str, std::size_t size) -> Cron {    // Cyprus
        return create_cron({str, size}, "Asia/Nicosia");
    }

    [[nodiscard]]
    inline auto operator""_CZ(const char* str, std::size_t size) -> Cron {    // Czech Republic
        return create_cron({str, size}, "Europe/Prague");
    }

    [[nodiscard]]
    inline auto operator""_DE(const char* str, std::size_t size) -> Cron {    // Germany
        return create_cron({str, size}, "Europe/Berlin");
    }

    [[nodiscard]]
    inline auto operator""_DJ(const char* str, std::size_t size) -> Cron {    // Djibouti
        return create_cron({str, size}, "Africa/Djibouti");
    }

    [[nodiscard]]
    inline auto operator""_DK(const char* str, std::size_t size) -> Cron {    // Denmark
        return create_cron({str, size}, "Europe/Copenhagen");
    }

    [[nodiscard]]
    inline auto operator""_DM(const char* str, std::size_t size) -> Cron {    // Dominica
        return create_cron({str, size}, "America/Dominica");
    }

    [[nodiscard]]
    inline auto operator""_DO(const char* str, std::size_t size) -> Cron {    // Dominican Republic
        return create_cron({str, size}, "America/Santo_Domingo");
    }

    [[nodiscard]]
    inline auto operator""_DZ(const char* str, std::size_t size) -> Cron {    // Algeria
        return create_cron({str, size}, "Africa/Algiers");
    }

    [[nodiscard]]
    inline auto operator""_EC(const char* str, std::size_t size) -> Cron {    // Ecuador
        return create_cron({str, size}, "America/Guayaquil");
    }

    [[nodiscard]]
    inline auto operator""_EE(const char* str, std::size_t size) -> Cron {    // Estonia
        return create_cron({str, size}, "Europe/Tallinn");
    }

    [[nodiscard]]
    inline auto operator""_EG(const char* str, std::size_t size) -> Cron {    // Egypt
        return create_cron({str, size}, "Africa/Cairo");
    }

    [[nodiscard]]
    inline auto operator""_EH(const char* str, std::size_t size) -> Cron {    // Western Sahara
        return create_cron({str, size}, "Africa/El_Aaiun");
    }

    [[nodiscard]]
    inline auto operator""_ER(const char* str, std::size_t size) -> Cron {    // Eritrea
        return create_cron({str, size}, "Africa/Asmara");
    }

    [[nodiscard]]
    inline auto operator""_ES(const char* str, std::size_t size) -> Cron {    // Spain
        return create_cron({str, size}, "Europe/Madrid");
    }

    [[nodiscard]]
    inline auto operator""_ET(const char* str, std::size_t size) -> Cron {    // Ethiopia
        return create_cron({str, size}, "Africa/Addis_Ababa");
    }

    [[nodiscard]]
    inline auto operator""_FI(const char* str, std::size_t size) -> Cron {    // Finland
        return create_cron({str, size}, "Europe/Helsinki");
    }

    [[nodiscard]]
    inline auto operator""_FJ(const char* str, std::size_t size) -> Cron {    // Fiji
        return create_cron({str, size}, "Pacific/Fiji");
    }

    [[nodiscard]]
    inline auto operator""_FK(const char* str, std::size_t size) -> Cron {    // Falkland Islands
        return create_cron({str, size}, "Atlantic/Stanley");
    }

    [[nodiscard]]
    inline auto operator""_FO(const char* str, std::size_t size) -> Cron {    // Faroe Islands
        return create_cron({str, size}, "Atlantic/Faroe");
    }

    [[nodiscard]]
    inline auto operator""_FR(const char* str, std::size_t size) -> Cron {    // France
        return create_cron({str, size}, "Europe/Paris");
    }

    [[nodiscard]]
    inline auto operator""_GA(const char* str, std::size_t size) -> Cron {    // Gabon
        return create_cron({str, size}, "Africa/Libreville");
    }

    [[nodiscard]]
    inline auto operator""_GB(const char* str, std::size_t size) -> Cron {    // Britain (UK)
        return create_cron({str, size}, "Europe/London");
    }

    [[nodiscard]]
    inline auto operator""_GD(const char* str, std::size_t size) -> Cron {    // Grenada
        return create_cron({str, size}, "America/Grenada");
    }

    [[nodiscard]]
    inline auto operator""_GE(const char* str, std::size_t size) -> Cron {    // Georgia
        return create_cron({str, size}, "Asia/Tbilisi");
    }

    [[nodiscard]]
    inline auto operator""_GF(const char* str, std::size_t size) -> Cron {    // French Guiana
        return create_cron({str, size}, "America/Cayenne");
    }

    [[nodiscard]]
    inline auto operator""_GG(const char* str, std::size_t size) -> Cron {    // Guernsey
        return create_cron({str, size}, "Europe/Guernsey");
    }

    [[nodiscard]]
    inline auto operator""_GH(const char* str, std::size_t size) -> Cron {    // Ghana
        return create_cron({str, size}, "Africa/Accra");
    }

    [[nodiscard]]
    inline auto operator""_GI(const char* str, std::size_t size) -> Cron {    // Gibraltar
        return create_cron({str, size}, "Europe/Gibraltar");
    }

    [[nodiscard]]
    inline auto operator""_GM(const char* str, std::size_t size) -> Cron {    // Gambia
        return create_cron({str, size}, "Africa/Banjul");
    }

    [[nodiscard]]
    inline auto operator""_GN(const char* str, std::size_t size) -> Cron {    // Guinea
        return create_cron({str, size}, "Africa/Conakry");
    }

    [[nodiscard]]
    inline auto operator""_GP(const char* str, std::size_t size) -> Cron {    // Guadeloupe
        return create_cron({str, size}, "America/Guadeloupe");
    }

    [[nodiscard]]
    inline auto operator""_GQ(const char* str, std::size_t size) -> Cron {    // Equatorial Guinea
        return create_cron({str, size}, "Africa/Malabo");
    }

    [[nodiscard]]
    inline auto operator""_GR(const char* str, std::size_t size) -> Cron {    // Greece
        return create_cron({str, size}, "Europe/Athens");
    }

    [[nodiscard]]
    inline auto operator""_GS(const char* str, std::size_t size) -> Cron {    // South Georgia & the South Sandwich Islands
        return create_cron({str, size}, "Atlantic/South_Georgia");
    }

    [[nodiscard]]
    inline auto operator""_GT(const char* str, std::size_t size) -> Cron {    // Guatemala
        return create_cron({str, size}, "America/Guatemala");
    }

    [[nodiscard]]
    inline auto operator""_GU(const char* str, std::size_t size) -> Cron {    // Guam
        return create_cron({str, size}, "Pacific/Guam");
    }

    [[nodiscard]]
    inline auto operator""_GW(const char* str, std::size_t size) -> Cron {    // Guinea-Bissau
        return create_cron({str, size}, "Africa/Bissau");
    }

    [[nodiscard]]
    inline auto operator""_GY(const char* str, std::size_t size) -> Cron {    // Guyana
        return create_cron({str, size}, "America/Guyana");
    }

    [[nodiscard]]
    inline auto operator""_HK(const char* str, std::size_t size) -> Cron {    // Hong Kong
        return create_cron({str, size}, "Asia/Hong_Kong");
    }

    [[nodiscard]]
    inline auto operator""_HN(const char* str, std::size_t size) -> Cron {    // Honduras
        return create_cron({str, size}, "America/Tegucigalpa");
    }

    [[nodiscard]]
    inline auto operator""_HR(const char* str, std::size_t size) -> Cron {    // Croatia
        return create_cron({str, size}, "Europe/Zagreb");
    }

    [[nodiscard]]
    inline auto operator""_HT(const char* str, std::size_t size) -> Cron {    // Haiti
        return create_cron({str, size}, "America/Port-au-Prince");
    }

    [[nodiscard]]
    inline auto operator""_HU(const char* str, std::size_t size) -> Cron {    // Hungary
        return create_cron({str, size}, "Europe/Budapest");
    }

    [[nodiscard]]
    inline auto operator""_IE(const char* str, std::size_t size) -> Cron {    // Ireland
        return create_cron({str, size}, "Europe/Dublin");
    }

    [[nodiscard]]
    inline auto operator""_IL(const char* str, std::size_t size) -> Cron {    // Israel
        return create_cron({str, size}, "Asia/Jerusalem");
    }

    [[nodiscard]]
    inline auto operator""_IM(const char* str, std::size_t size) -> Cron {    // Isle of Man
        return create_cron({str, size}, "Europe/Isle_of_Man");
    }

    [[nodiscard]]
    inline auto operator""_IN(const char* str, std::size_t size) -> Cron {    // India
        return create_cron({str, size}, "Asia/Kolkata");
    }

    [[nodiscard]]
    inline auto operator""_IO(const char* str, std::size_t size) -> Cron {    // British Indian Ocean Territory
        return create_cron({str, size}, "Indian/Chagos");
    }

    [[nodiscard]]
    inline auto operator""_IQ(const char* str, std::size_t size) -> Cron {    // Iraq
        return create_cron({str, size}, "Asia/Baghdad");
    }

    [[nodiscard]]
    inline auto operator""_IR(const char* str, std::size_t size) -> Cron {    // Iran
        return create_cron({str, size}, "Asia/Tehran");
    }

    [[nodiscard]]
    inline auto operator""_IS(const char* str, std::size_t size) -> Cron {    // Iceland
        return create_cron({str, size}, "Atlantic/Reykjavik");
    }

    [[nodiscard]]
    inline auto operator""_IT(const char* str, std::size_t size) -> Cron {    // Italy
        return create_cron({str, size}, "Europe/Rome");
    }

    [[nodiscard]]
    inline auto operator""_JE(const char* str, std::size_t size) -> Cron {    // Jersey
        return create_cron({str, size}, "Europe/Jersey");
    }

    [[nodiscard]]
    inline auto operator""_JM(const char* str, std::size_t size) -> Cron {    // Jamaica
        return create_cron({str, size}, "America/Jamaica");
    }

    [[nodiscard]]
    inline auto operator""_JO(const char* str, std::size_t size) -> Cron {    // Jordan
        return create_cron({str, size}, "Asia/Amman");
    }

    [[nodiscard]]
    inline auto operator""_JP(const char* str, std::size_t size) -> Cron {    // Japan
        return create_cron({str, size}, "Asia/Tokyo");
    }

    [[nodiscard]]
    inline auto operator""_KE(const char* str, std::size_t size) -> Cron {    // Kenya
        return create_cron({str, size}, "Africa/Nairobi");
    }

    [[nodiscard]]
    inline auto operator""_KG(const char* str, std::size_t size) -> Cron {    // Kyrgyzstan
        return create_cron({str, size}, "Asia/Bishkek");
    }

    [[nodiscard]]
    inline auto operator""_KH(const char* str, std::size_t size) -> Cron {    // Cambodia
        return create_cron({str, size}, "Asia/Phnom_Penh");
    }

    [[nodiscard]]
    inline auto operator""_KM(const char* str, std::size_t size) -> Cron {    // Comoros
        return create_cron({str, size}, "Indian/Comoro");
    }

    [[nodiscard]]
    inline auto operator""_KN(const char* str, std::size_t size) -> Cron {    // St Kitts & Nevis
        return create_cron({str, size}, "America/St_Kitts");
    }

    [[nodiscard]]
    inline auto operator""_KP(const char* str, std::size_t size) -> Cron {    // Korea (North)
        return create_cron({str, size}, "Asia/Pyongyang");
    }

    [[nodiscard]]
    inline auto operator""_KR(const char* str, std::size_t size) -> Cron {    // Korea (South)
        return create_cron({str, size}, "Asia/Seoul");
    }

    [[nodiscard]]
    inline auto operator""_KW(const char* str, std::size_t size) -> Cron {    // Kuwait
        return create_cron({str, size}, "Asia/Kuwait");
    }

    [[nodiscard]]
    inline auto operator""_KY(const char* str, std::size_t size) -> Cron {    // Cayman Islands
        return create_cron({str, size}, "America/Cayman");
    }

    [[nodiscard]]
    inline auto operator""_KZ(const char* str, std::size_t size) -> Cron {    // Kazakhstan
        return create_cron({str, size}, "Asia/Almaty");
    }

    [[nodiscard]]
    inline auto operator""_LA(const char* str, std::size_t size) -> Cron {    // Laos
        return create_cron({str, size}, "Asia/Vientiane");
    }

    [[nodiscard]]
    inline auto operator""_LB(const char* str, std::size_t size) -> Cron {    // Lebanon
        return create_cron({str, size}, "Asia/Beirut");
    }

    [[nodiscard]]
    inline auto operator""_LC(const char* str, std::size_t size) -> Cron {    // St Lucia
        return create_cron({str, size}, "America/St_Lucia");
    }

    [[nodiscard]]
    inline auto operator""_LI(const char* str, std::size_t size) -> Cron {    // Liechtenstein
        return create_cron({str, size}, "Europe/Vaduz");
    }

    [[nodiscard]]
    inline auto operator""_LK(const char* str, std::size_t size) -> Cron {    // Sri Lanka
        return create_cron({str, size}, "Asia/Colombo");
    }

    [[nodiscard]]
    inline auto operator""_LR(const char* str, std::size_t size) -> Cron {    // Liberia
        return create_cron({str, size}, "Africa/Monrovia");
    }

    [[nodiscard]]
    inline auto operator""_LS(const char* str, std::size_t size) -> Cron {    // Lesotho
        return create_cron({str, size}, "Africa/Maseru");
    }

    [[nodiscard]]
    inline auto operator""_LT(const char* str, std::size_t size) -> Cron {    // Lithuania
        return create_cron({str, size}, "Europe/Vilnius");
    }

    [[nodiscard]]
    inline auto operator""_LU(const char* str, std::size_t size) -> Cron {    // Luxembourg
        return create_cron({str, size}, "Europe/Luxembourg");
    }

    [[nodiscard]]
    inline auto operator""_LV(const char* str, std::size_t size) -> Cron {    // Latvia
        return create_cron({str, size}, "Europe/Riga");
    }

    [[nodiscard]]
    inline auto operator""_LY(const char* str, std::size_t size) -> Cron {    // Libya
        return create_cron({str, size}, "Africa/Tripoli");
    }

    [[nodiscard]]
    inline auto operator""_MA(const char* str, std::size_t size) -> Cron {    // Morocco
        return create_cron({str, size}, "Africa/Casablanca");
    }

    [[nodiscard]]
    inline auto operator""_MC(const char* str, std::size_t size) -> Cron {    // Monaco
        return create_cron({str, size}, "Europe/Monaco");
    }

    [[nodiscard]]
    inline auto operator""_MD(const char* str, std::size_t size) -> Cron {    // Moldova
        return create_cron({str, size}, "Europe/Chisinau");
    }

    [[nodiscard]]
    inline auto operator""_ME(const char* str, std::size_t size) -> Cron {    // Montenegro
        return create_cron({str, size}, "Europe/Podgorica");
    }

    [[nodiscard]]
    inline auto operator""_MF(const char* str, std::size_t size) -> Cron {    // St Martin (French)
        return create_cron({str, size}, "America/Marigot");
    }

    [[nodiscard]]
    inline auto operator""_MG(const char* str, std::size_t size) -> Cron {    // Madagascar
        return create_cron({str, size}, "Indian/Antananarivo");
    }

    [[nodiscard]]
    inline auto operator""_MK(const char* str, std::size_t size) -> Cron {    // North Macedonia
        return create_cron({str, size}, "Europe/Skopje");
    }

    [[nodiscard]]
    inline auto operator""_ML(const char* str, std::size_t size) -> Cron {    // Mali
        return create_cron({str, size}, "Africa/Bamako");
    }

    [[nodiscard]]
    inline auto operator""_MM(const char* str, std::size_t size) -> Cron {    // Myanmar (Burma)
        return create_cron({str, size}, "Asia/Yangon");
    }

    [[nodiscard]]
    inline auto operator""_MO(const char* str, std::size_t size) -> Cron {    // Macau
        return create_cron({str, size}, "Asia/Macau");
    }

    [[nodiscard]]
    inline auto operator""_MP(const char* str, std::size_t size) -> Cron {    // Northern Mariana Islands
        return create_cron({str, size}, "Pacific/Saipan");
    }

    [[nodiscard]]
    inline auto operator""_MQ(const char* str, std::size_t size) -> Cron {    // Martinique
        return create_cron({str, size}, "America/Martinique");
    }

    [[nodiscard]]
    inline auto operator""_MR(const char* str, std::size_t size) -> Cron {    // Mauritania
        return create_cron({str, size}, "Africa/Nouakchott");
    }

    [[nodiscard]]
    inline auto operator""_MS(const char* str, std::size_t size) -> Cron {    // Montserrat
        return create_cron({str, size}, "America/Montserrat");
    }

    [[nodiscard]]
    inline auto operator""_MT(const char* str, std::size_t size) -> Cron {    // Malta
        return create_cron({str, size}, "Europe/Malta");
    }

    [[nodiscard]]
    inline auto operator""_MU(const char* str, std::size_t size) -> Cron {    // Mauritius
        return create_cron({str, size}, "Indian/Mauritius");
    }

    [[nodiscard]]
    inline auto operator""_MV(const char* str, std::size_t size) -> Cron {    // Maldives
        return create_cron({str, size}, "Indian/Maldives");
    }

    [[nodiscard]]
    inline auto operator""_MW(const char* str, std::size_t size) -> Cron {    // Malawi
        return create_cron({str, size}, "Africa/Blantyre");
    }

    [[nodiscard]]
    inline auto operator""_MY(const char* str, std::size_t size) -> Cron {    // Malaysia
        return create_cron({str, size}, "Asia/Kuala_Lumpur");
    }

    [[nodiscard]]
    inline auto operator""_MZ(const char* str, std::size_t size) -> Cron {    // Mozambique
        return create_cron({str, size}, "Africa/Maputo");
    }

    [[nodiscard]]
    inline auto operator""_NA(const char* str, std::size_t size) -> Cron {    // Namibia
        return create_cron({str, size}, "Africa/Windhoek");
    }

    [[nodiscard]]
    inline auto operator""_NC(const char* str, std::size_t size) -> Cron {    // New Caledonia
        return create_cron({str, size}, "Pacific/Noumea");
    }

    [[nodiscard]]
    inline auto operator""_NE(const char* str, std::size_t size) -> Cron {    // Niger
        return create_cron({str, size}, "Africa/Niamey");
    }

    [[nodiscard]]
    inline auto operator""_NF(const char* str, std::size_t size) -> Cron {    // Norfolk Island
        return create_cron({str, size}, "Pacific/Norfolk");
    }

    [[nodiscard]]
    inline auto operator""_NG(const char* str, std::size_t size) -> Cron {    // Nigeria
        return create_cron({str, size}, "Africa/Lagos");
    }

    [[nodiscard]]
    inline auto operator""_NI(const char* str, std::size_t size) -> Cron {    // Nicaragua
        return create_cron({str, size}, "America/Managua");
    }

    [[nodiscard]]
    inline auto operator""_NL(const char* str, std::size_t size) -> Cron {    // Netherlands
        return create_cron({str, size}, "Europe/Amsterdam");
    }

    [[nodiscard]]
    inline auto operator""_NO(const char* str, std::size_t size) -> Cron {    // Norway
        return create_cron({str, size}, "Europe/Oslo");
    }

    [[nodiscard]]
    inline auto operator""_NP(const char* str, std::size_t size) -> Cron {    // Nepal
        return create_cron({str, size}, "Asia/Kathmandu");
    }

    [[nodiscard]]
    inline auto operator""_NR(const char* str, std::size_t size) -> Cron {    // Nauru
        return create_cron({str, size}, "Pacific/Nauru");
    }

    [[nodiscard]]
    inline auto operator""_NU(const char* str, std::size_t size) -> Cron {    // Niue
        return create_cron({str, size}, "Pacific/Niue");
    }

    [[nodiscard]]
    inline auto operator""_NZ(const char* str, std::size_t size) -> Cron {    // New Zealand
        return create_cron({str, size}, "Pacific/Auckland");
    }

    [[nodiscard]]
    inline auto operator""_OM(const char* str, std::size_t size) -> Cron {    // Oman
        return create_cron({str, size}, "Asia/Muscat");
    }

    [[nodiscard]]
    inline auto operator""_PA(const char* str, std::size_t size) -> Cron {    // Panama
        return create_cron({str, size}, "America/Panama");
    }

    [[nodiscard]]
    inline auto operator""_PE(const char* str, std::size_t size) -> Cron {    // Peru
        return create_cron({str, size}, "America/Lima");
    }

    [[nodiscard]]
    inline auto operator""_PH(const char* str, std::size_t size) -> Cron {    // Philippines
        return create_cron({str, size}, "Asia/Manila");
    }

    [[nodiscard]]
    inline auto operator""_PK(const char* str, std::size_t size) -> Cron {    // Pakistan
        return create_cron({str, size}, "Asia/Karachi");
    }

    [[nodiscard]]
    inline auto operator""_PL(const char* str, std::size_t size) -> Cron {    // Poland
        return create_cron({str, size}, "Europe/Warsaw");
    }

    [[nodiscard]]
    inline auto operator""_PM(const char* str, std::size_t size) -> Cron {    // St Pierre & Miquelon
        return create_cron({str, size}, "America/Miquelon");
    }

    [[nodiscard]]
    inline auto operator""_PN(const char* str, std::size_t size) -> Cron {    // Pitcairn
        return create_cron({str, size}, "Pacific/Pitcairn");
    }

    [[nodiscard]]
    inline auto operator""_PR(const char* str, std::size_t size) -> Cron {    // Puerto Rico
        return create_cron({str, size}, "America/Puerto_Rico");
    }

    [[nodiscard]]
    inline auto operator""_PT(const char* str, std::size_t size) -> Cron {    // Portugal
        return create_cron({str, size}, "Europe/Lisbon");
    }

    [[nodiscard]]
    inline auto operator""_PW(const char* str, std::size_t size) -> Cron {    // Palau
        return create_cron({str, size}, "Pacific/Palau");
    }

    [[nodiscard]]
    inline auto operator""_PY(const char* str, std::size_t size) -> Cron {    // Paraguay
        return create_cron({str, size}, "America/Asuncion");
    }

    [[nodiscard]]
    inline auto operator""_QA(const char* str, std::size_t size) -> Cron {    // Qatar
        return create_cron({str, size}, "Asia/Qatar");
    }

    [[nodiscard]]
    inline auto operator""_RE(const char* str, std::size_t size) -> Cron {    // Reunion
        return create_cron({str, size}, "Indian/Reunion");
    }

    [[nodiscard]]
    inline auto operator""_RO(const char* str, std::size_t size) -> Cron {    // Romania
        return create_cron({str, size}, "Europe/Bucharest");
    }

    [[nodiscard]]
    inline auto operator""_RS(const char* str, std::size_t size) -> Cron {    // Serbia
        return create_cron({str, size}, "Europe/Belgrade");
    }

    [[nodiscard]]
    inline auto operator""_RW(const char* str, std::size_t size) -> Cron {    // Rwanda
        return create_cron({str, size}, "Africa/Kigali");
    }

    [[nodiscard]]
    inline auto operator""_SA(const char* str, std::size_t size) -> Cron {    // Saudi Arabia
        return create_cron({str, size}, "Asia/Riyadh");
    }

    [[nodiscard]]
    inline auto operator""_SB(const char* str, std::size_t size) -> Cron {    // Solomon Islands
        return create_cron({str, size}, "Pacific/Guadalcanal");
    }

    [[nodiscard]]
    inline auto operator""_SC(const char* str, std::size_t size) -> Cron {    // Seychelles
        return create_cron({str, size}, "Indian/Mahe");
    }

    [[nodiscard]]
    inline auto operator""_SD(const char* str, std::size_t size) -> Cron {    // Sudan
        return create_cron({str, size}, "Africa/Khartoum");
    }

    [[nodiscard]]
    inline auto operator""_SE(const char* str, std::size_t size) -> Cron {    // Sweden
        return create_cron({str, size}, "Europe/Stockholm");
    }

    [[nodiscard]]
    inline auto operator""_SG(const char* str, std::size_t size) -> Cron {    // Singapore
        return create_cron({str, size}, "Asia/Singapore");
    }

    [[nodiscard]]
    inline auto operator""_SH(const char* str, std::size_t size) -> Cron {    // St Helena
        return create_cron({str, size}, "Atlantic/St_Helena");
    }

    [[nodiscard]]
    inline auto operator""_SI(const char* str, std::size_t size) -> Cron {    // Slovenia
        return create_cron({str, size}, "Europe/Ljubljana");
    }

    [[nodiscard]]
    inline auto operator""_SJ(const char* str, std::size_t size) -> Cron {    // Svalbard & Jan Mayen
        return create_cron({str, size}, "Arctic/Longyearbyen");
    }

    [[nodiscard]]
    inline auto operator""_SK(const char* str, std::size_t size) -> Cron {    // Slovakia
        return create_cron({str, size}, "Europe/Bratislava");
    }

    [[nodiscard]]
    inline auto operator""_SL(const char* str, std::size_t size) -> Cron {    // Sierra Leone
        return create_cron({str, size}, "Africa/Freetown");
    }

    [[nodiscard]]
    inline auto operator""_SM(const char* str, std::size_t size) -> Cron {    // San Marino
        return create_cron({str, size}, "Europe/San_Marino");
    }

    [[nodiscard]]
    inline auto operator""_SN(const char* str, std::size_t size) -> Cron {    // Senegal
        return create_cron({str, size}, "Africa/Dakar");
    }

    [[nodiscard]]
    inline auto operator""_SO(const char* str, std::size_t size) -> Cron {    // Somalia
        return create_cron({str, size}, "Africa/Mogadishu");
    }

    [[nodiscard]]
    inline auto operator""_SR(const char* str, std::size_t size) -> Cron {    // Suriname
        return create_cron({str, size}, "America/Paramaribo");
    }

    [[nodiscard]]
    inline auto operator""_SS(const char* str, std::size_t size) -> Cron {    // South Sudan
        return create_cron({str, size}, "Africa/Juba");
    }

    [[nodiscard]]
    inline auto operator""_ST(const char* str, std::size_t size) -> Cron {    // Sao Tome & Principe
        return create_cron({str, size}, "Africa/Sao_Tome");
    }

    [[nodiscard]]
    inline auto operator""_SV(const char* str, std::size_t size) -> Cron {    // El Salvador
        return create_cron({str, size}, "America/El_Salvador");
    }

    [[nodiscard]]
    inline auto operator""_SX(const char* str, std::size_t size) -> Cron {    // St Maarten (Dutch)
        return create_cron({str, size}, "America/Lower_Princes");
    }

    [[nodiscard]]
    inline auto operator""_SY(const char* str, std::size_t size) -> Cron {    // Syria
        return create_cron({str, size}, "Asia/Damascus");
    }

    [[nodiscard]]
    inline auto operator""_SZ(const char* str, std::size_t size) -> Cron {    // Eswatini (Swaziland)
        return create_cron({str, size}, "Africa/Mbabane");
    }

    [[nodiscard]]
    inline auto operator""_TC(const char* str, std::size_t size) -> Cron {    // Turks & Caicos Is
        return create_cron({str, size}, "America/Grand_Turk");
    }

    [[nodiscard]]
    inline auto operator""_TD(const char* str, std::size_t size) -> Cron {    // Chad
        return create_cron({str, size}, "Africa/Ndjamena");
    }

    [[nodiscard]]
    inline auto operator""_TF(const char* str, std::size_t size) -> Cron {    // French S. Terr.
        return create_cron({str, size}, "Indian/Kerguelen");
    }

    [[nodiscard]]
    inline auto operator""_TG(const char* str, std::size_t size) -> Cron {    // Togo
        return create_cron({str, size}, "Africa/Lome");
    }

    [[nodiscard]]
    inline auto operator""_TH(const char* str, std::size_t size) -> Cron {    // Thailand
        return create_cron({str, size}, "Asia/Bangkok");
    }

    [[nodiscard]]
    inline auto operator""_TJ(const char* str, std::size_t size) -> Cron {    // Tajikistan
        return create_cron({str, size}, "Asia/Dushanbe");
    }

    [[nodiscard]]
    inline auto operator""_TK(const char* str, std::size_t size) -> Cron {    // Tokelau
        return create_cron({str, size}, "Pacific/Fakaofo");
    }

    [[nodiscard]]
    inline auto operator""_TL(const char* str, std::size_t size) -> Cron {    // East Timor
        return create_cron({str, size}, "Asia/Dili");
    }

    [[nodiscard]]
    inline auto operator""_TM(const char* str, std::size_t size) -> Cron {    // Turkmenistan
        return create_cron({str, size}, "Asia/Ashgabat");
    }

    [[nodiscard]]
    inline auto operator""_TN(const char* str, std::size_t size) -> Cron {    // Tunisia
        return create_cron({str, size}, "Africa/Tunis");
    }

    [[nodiscard]]
    inline auto operator""_TO(const char* str, std::size_t size) -> Cron {    // Tonga
        return create_cron({str, size}, "Pacific/Tongatapu");
    }

    [[nodiscard]]
    inline auto operator""_TR(const char* str, std::size_t size) -> Cron {    // Turkey
        return create_cron({str, size}, "Europe/Istanbul");
    }

    [[nodiscard]]
    inline auto operator""_TT(const char* str, std::size_t size) -> Cron {    // Trinidad & Tobago
        return create_cron({str, size}, "America/Port_of_Spain");
    }

    [[nodiscard]]
    inline auto operator""_TV(const char* str, std::size_t size) -> Cron {    // Tuvalu
        return create_cron({str, size}, "Pacific/Funafuti");
    }

    [[nodiscard]]
    inline auto operator""_TW(const char* str, std::size_t size) -> Cron {    // Taiwan
        return create_cron({str, size}, "Asia/Taipei");
    }

    [[nodiscard]]
    inline auto operator""_TZ(const char* str, std::size_t size) -> Cron {    // Tanzania
        return create_cron({str, size}, "Africa/Dar_es_Salaam");
    }

    [[nodiscard]]
    inline auto operator""_UA(const char* str, std::size_t size) -> Cron {    // Ukraine
        return create_cron({str, size}, "Europe/Kyiv");
    }

    [[nodiscard]]
    inline auto operator""_UG(const char* str, std::size_t size) -> Cron {    // Uganda
        return create_cron({str, size}, "Africa/Kampala");
    }

    [[nodiscard]]
    inline auto operator""_UY(const char* str, std::size_t size) -> Cron {    // Uruguay
        return create_cron({str, size}, "America/Montevideo");
    }

    [[nodiscard]]
    inline auto operator""_UZ(const char* str, std::size_t size) -> Cron {    // Uzbekistan
        return create_cron({str, size}, "Asia/Tashkent");
    }

    [[nodiscard]]
    inline auto operator""_VA(const char* str, std::size_t size) -> Cron {    // Vatican City
        return create_cron({str, size}, "Europe/Vatican");
    }

    [[nodiscard]]
    inline auto operator""_VC(const char* str, std::size_t size) -> Cron {    // St Vincent
        return create_cron({str, size}, "America/St_Vincent");
    }

    [[nodiscard]]
    inline auto operator""_VE(const char* str, std::size_t size) -> Cron {    // Venezuela
        return create_cron({str, size}, "America/Caracas");
    }

    [[nodiscard]]
    inline auto operator""_VG(const char* str, std::size_t size) -> Cron {    // Virgin Islands (UK)
        return create_cron({str, size}, "America/Tortola");
    }

    [[nodiscard]]
    inline auto operator""_VI(const char* str, std::size_t size) -> Cron {    // Virgin Islands (US)
        return create_cron({str, size}, "America/St_Thomas");
    }

    [[nodiscard]]
    inline auto operator""_VN(const char* str, std::size_t size) -> Cron {    // Vietnam
        return create_cron({str, size}, "Asia/Ho_Chi_Minh");
    }

    [[nodiscard]]
    inline auto operator""_VU(const char* str, std::size_t size) -> Cron {    // Vanuatu
        return create_cron({str, size}, "Pacific/Efate");
    }

    [[nodiscard]]
    inline auto operator""_WF(const char* str, std::size_t size) -> Cron {    // Wallis & Futuna
        return create_cron({str, size}, "Pacific/Wallis");
    }

    [[nodiscard]]
    inline auto operator""_WS(const char* str, std::size_t size) -> Cron {    // Samoa (western)
        return create_cron({str, size}, "Pacific/Apia");
    }

    [[nodiscard]]
    inline auto operator""_YE(const char* str, std::size_t size) -> Cron {    // Yemen
        return create_cron({str, size}, "Asia/Aden");
    }

    [[nodiscard]]
    inline auto operator""_YT(const char* str, std::size_t size) -> Cron {    // Mayotte
        return create_cron({str, size}, "Indian/Mayotte");
    }

    [[nodiscard]]
    inline auto operator""_ZA(const char* str, std::size_t size) -> Cron {    // South Africa
        return create_cron({str, size}, "Africa/Johannesburg");
    }

    [[nodiscard]]
    inline auto operator""_ZM(const char* str, std::size_t size) -> Cron {    // Zambia
        return create_cron({str, size}, "Africa/Lusaka");
    }

    [[nodiscard]]
    inline auto operator""_ZW(const char* str, std::size_t size) -> Cron {    // Zimbabwe
        return create_cron({str, size}, "Africa/Harare");
    }


    /// Regions

    [[nodiscard]]
    inline auto operator""_US_ET(const char* str, std::size_t size) -> Cron {    // Eastern Time
        return create_cron({str, size}, "America/New_York");
    }

    [[nodiscard]]
    inline auto operator""_US_CT(const char* str, std::size_t size) -> Cron {    // Central Time
        return create_cron({str, size}, "America/Chicago");
    }

    [[nodiscard]]
    inline auto operator""_US_MT(const char* str, std::size_t size) -> Cron {    // Mountain Time
        return create_cron({str, size}, "America/Denver");
    }

    [[nodiscard]]
    inline auto operator""_US_PT(const char* str, std::size_t size) -> Cron {    // Pacific Time
        return create_cron({str, size}, "America/Los_Angeles");
    }

    [[nodiscard]]
    inline auto operator""_US_AZ(const char* str, std::size_t size) -> Cron {    // Arizona
        return create_cron({str, size}, "America/Phoenix");
    }

    [[nodiscard]]
    inline auto operator""_US_AK(const char* str, std::size_t size) -> Cron {    // Alaska
        return create_cron({str, size}, "America/Anchorage");
    }

    [[nodiscard]]
    inline auto operator""_US_HI(const char* str, std::size_t size) -> Cron {    // Hawaii
        return create_cron({str, size}, "Pacific/Honolulu");
    }

    [[nodiscard]]
    inline auto operator""_CA_NL(const char* str, std::size_t size) -> Cron {    // Newfoundland
        return create_cron({str, size}, "America/St_Johns");
    }

    [[nodiscard]]
    inline auto operator""_CA_NS(const char* str, std::size_t size) -> Cron {    // Nova Scotia
        return create_cron({str, size}, "America/Halifax");
    }

    [[nodiscard]]
    inline auto operator""_CA_NB(const char* str, std::size_t size) -> Cron {    // New Brunswick
        return create_cron({str, size}, "America/Moncton");
    }

    [[nodiscard]]
    inline auto operator""_CA_QC(const char* str, std::size_t size) -> Cron {    // Quebec
        return create_cron({str, size}, "America/Toronto");
    }

    [[nodiscard]]
    inline auto operator""_CA_ON(const char* str, std::size_t size) -> Cron {    // Ontario
        return create_cron({str, size}, "America/Toronto");
    }

    [[nodiscard]]
    inline auto operator""_CA_MB(const char* str, std::size_t size) -> Cron {    // Manitoba
        return create_cron({str, size}, "America/Winnipeg");
    }

    [[nodiscard]]
    inline auto operator""_CA_SK(const char* str, std::size_t size) -> Cron {    // Saskatchewan
        return create_cron({str, size}, "America/Regina");
    }

    [[nodiscard]]
    inline auto operator""_CA_AB(const char* str, std::size_t size) -> Cron {    // Alberta
        return create_cron({str, size}, "America/Edmonton");
    }

    [[nodiscard]]
    inline auto operator""_CA_BC(const char* str, std::size_t size) -> Cron {    // British Columbia
        return create_cron({str, size}, "America/Vancouver");
    }

    [[nodiscard]]
    inline auto operator""_CA_YT(const char* str, std::size_t size) -> Cron {    // Yukon
        return create_cron({str, size}, "America/Whitehorse");
    }

    [[nodiscard]]
    inline auto operator""_AU_NSW(const char* str, std::size_t size) -> Cron {    // New South Wales
        return create_cron({str, size}, "Australia/Sydney");
    }

    [[nodiscard]]
    inline auto operator""_AU_VIC(const char* str, std::size_t size) -> Cron {    // Victoria
        return create_cron({str, size}, "Australia/Melbourne");
    }

    [[nodiscard]]
    inline auto operator""_AU_QLD(const char* str, std::size_t size) -> Cron {    // Queensland
        return create_cron({str, size}, "Australia/Brisbane");
    }

    [[nodiscard]]
    inline auto operator""_AU_SA(const char* str, std::size_t size) -> Cron {    // South Australia
        return create_cron({str, size}, "Australia/Adelaide");
    }

    [[nodiscard]]
    inline auto operator""_AU_WA(const char* str, std::size_t size) -> Cron {    // Western Australia
        return create_cron({str, size}, "Australia/Perth");
    }

    [[nodiscard]]
    inline auto operator""_AU_TAS(const char* str, std::size_t size) -> Cron {    // Tasmania
        return create_cron({str, size}, "Australia/Hobart");
    }

    [[nodiscard]]
    inline auto operator""_AU_NT(const char* str, std::size_t size) -> Cron {    // Northern Territory
        return create_cron({str, size}, "Australia/Darwin");
    }

    [[nodiscard]]
    inline auto operator""_BR_SP(const char* str, std::size_t size) -> Cron {    // Sao Paulo
        return create_cron({str, size}, "America/Sao_Paulo");
    }

    [[nodiscard]]
    inline auto operator""_BR_BA(const char* str, std::size_t size) -> Cron {    // Bahia
        return create_cron({str, size}, "America/Bahia");
    }

    [[nodiscard]]
    inline auto operator""_BR_AM(const char* str, std::size_t size) -> Cron {    // Amazonas
        return create_cron({str, size}, "America/Manaus");
    }

    [[nodiscard]]
    inline auto operator""_BR_AC(const char* str, std::size_t size) -> Cron {    // Acre
        return create_cron({str, size}, "America/Rio_Branco");
    }

    [[nodiscard]]
    inline auto operator""_MX_CMX(const char* str, std::size_t size) -> Cron {    // Mexico City
        return create_cron({str, size}, "America/Mexico_City");
    }

    [[nodiscard]]
    inline auto operator""_MX_ROO(const char* str, std::size_t size) -> Cron {    // Quintana Roo
        return create_cron({str, size}, "America/Cancun");
    }

    [[nodiscard]]
    inline auto operator""_MX_SON(const char* str, std::size_t size) -> Cron {    // Sonora
        return create_cron({str, size}, "America/Hermosillo");
    }

    [[nodiscard]]
    inline auto operator""_MX_BCN(const char* str, std::size_t size) -> Cron {    // Baja California
        return create_cron({str, size}, "America/Tijuana");
    }

    [[nodiscard]]
    inline auto operator""_ID_JK(const char* str, std::size_t size) -> Cron {    // Jakarta
        return create_cron({str, size}, "Asia/Jakarta");
    }

    [[nodiscard]]
    inline auto operator""_ID_BA(const char* str, std::size_t size) -> Cron {    // Bali
        return create_cron({str, size}, "Asia/Makassar");
    }

    [[nodiscard]]
    inline auto operator""_ID_PA(const char* str, std::size_t size) -> Cron {    // Papua
        return create_cron({str, size}, "Asia/Jayapura");
    }

    [[nodiscard]]
    inline auto operator""_RU_KGD(const char* str, std::size_t size) -> Cron {    // Kaliningrad
        return create_cron({str, size}, "Europe/Kaliningrad");
    }

    [[nodiscard]]
    inline auto operator""_RU_MOW(const char* str, std::size_t size) -> Cron {    // Moscow
        return create_cron({str, size}, "Europe/Moscow");
    }

    [[nodiscard]]
    inline auto operator""_RU_SAM(const char* str, std::size_t size) -> Cron {    // Samara
        return create_cron({str, size}, "Europe/Samara");
    }

    [[nodiscard]]
    inline auto operator""_RU_SVE(const char* str, std::size_t size) -> Cron {    // Yekaterinburg
        return create_cron({str, size}, "Asia/Yekaterinburg");
    }

    [[nodiscard]]
    inline auto operator""_RU_OMS(const char* str, std::size_t size) -> Cron {    // Omsk
        return create_cron({str, size}, "Asia/Omsk");
    }

    [[nodiscard]]
    inline auto operator""_RU_NVS(const char* str, std::size_t size) -> Cron {    // Novosibirsk
        return create_cron({str, size}, "Asia/Novosibirsk");
    }

    [[nodiscard]]
    inline auto operator""_RU_KYA(const char* str, std::size_t size) -> Cron {    // Krasnoyarsk
        return create_cron({str, size}, "Asia/Krasnoyarsk");
    }

    [[nodiscard]]
    inline auto operator""_RU_IRK(const char* str, std::size_t size) -> Cron {    // Irkutsk
        return create_cron({str, size}, "Asia/Irkutsk");
    }

    [[nodiscard]]
    inline auto operator""_RU_SA(const char* str, std::size_t size) -> Cron {    // Yakutia
        return create_cron({str, size}, "Asia/Yakutsk");
    }

    [[nodiscard]]
    inline auto operator""_RU_PRI(const char* str, std::size_t size) -> Cron {    // Vladivostok
        return create_cron({str, size}, "Asia/Vladivostok");
    }

    [[nodiscard]]
    inline auto operator""_RU_KAM(const char* str, std::size_t size) -> Cron {    // Kamchatka
        return create_cron({str, size}, "Asia/Kamchatka");
    }

    [[nodiscard]]
    inline auto operator""_ES_CN(const char* str, std::size_t size) -> Cron {    // Canary Islands
        return create_cron({str, size}, "Atlantic/Canary");
    }

}    // namespace TimeZoneLiterals
