/* Native C11 State Grid 698 object dispatcher. */

#include <stddef.h>
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/object/generated/nd_obj_catalog_ids.h"
#include "components/profiles/stategrid_single/protocol698/nd698_legacy.h"

static const uint32_t k_sg698_get_keys[] = {
    0x00000100u,
    0x00000200u,
    0x00000201u,
    0x00000202u,
    0x00000203u,
    0x00000204u,
    0x00000205u,
    0x00000206u,
    0x00000207u,
    0x00000208u,
    0x00000209u,
    0x0000020Au,
    0x0000020Bu,
    0x0000020Cu,
    0x0000020Du,
    0x00000300u,
    0x00000400u,
    0x00000401u,
    0x00000402u,
    0x00000403u,
    0x00000404u,
    0x00000405u,
    0x00000406u,
    0x00000407u,
    0x00000408u,
    0x00000409u,
    0x0000040Au,
    0x0000040Bu,
    0x0000040Cu,
    0x0000040Du,
    0x00000500u,
    0x00100100u,
    0x00100200u,
    0x00100201u,
    0x00100202u,
    0x00100203u,
    0x00100204u,
    0x00100205u,
    0x00100206u,
    0x00100207u,
    0x00100208u,
    0x00100209u,
    0x0010020Au,
    0x0010020Bu,
    0x0010020Cu,
    0x0010020Du,
    0x00100300u,
    0x00100400u,
    0x00100401u,
    0x00100402u,
    0x00100403u,
    0x00100404u,
    0x00100405u,
    0x00100406u,
    0x00100407u,
    0x00100408u,
    0x00100409u,
    0x0010040Au,
    0x0010040Bu,
    0x0010040Cu,
    0x0010040Du,
    0x00100500u,
    0x00200100u,
    0x00200200u,
    0x00200201u,
    0x00200202u,
    0x00200203u,
    0x00200204u,
    0x00200205u,
    0x00200206u,
    0x00200207u,
    0x00200208u,
    0x00200209u,
    0x0020020Au,
    0x0020020Bu,
    0x0020020Cu,
    0x0020020Du,
    0x00200300u,
    0x00200400u,
    0x00200401u,
    0x00200402u,
    0x00200403u,
    0x00200404u,
    0x00200405u,
    0x00200406u,
    0x00200407u,
    0x00200408u,
    0x00200409u,
    0x0020040Au,
    0x0020040Bu,
    0x0020040Cu,
    0x0020040Du,
    0x00200500u,
    0x11000100u,
    0x11000200u,
    0x11000300u,
    0x20000100u,
    0x20000200u,
    0x20000201u,
    0x20000300u,
    0x20010100u,
    0x20010200u,
    0x20010201u,
    0x20010300u,
    0x20010400u,
    0x20040100u,
    0x20040200u,
    0x20040201u,
    0x20040202u,
    0x20040300u,
    0x20060100u,
    0x20060200u,
    0x20060201u,
    0x20060202u,
    0x20060300u,
    0x20070100u,
    0x20070200u,
    0x20070201u,
    0x20070300u,
    0x200A0100u,
    0x200A0200u,
    0x200A0201u,
    0x200A0202u,
    0x200A0300u,
    0x200F0100u,
    0x200F0200u,
    0x200F0300u,
    0x20100100u,
    0x20100200u,
    0x20100300u,
    0x20110100u,
    0x20110200u,
    0x20110300u,
    0x20130100u,
    0x20130200u,
    0x20130300u,
    0x20140100u,
    0x20140200u,
    0x20140201u,
    0x20140202u,
    0x20140203u,
    0x20140204u,
    0x20140205u,
    0x20140206u,
    0x20140207u,
    0x20140300u,
    0x20150100u,
    0x20150200u,
    0x20150300u,
    0x20150400u,
    0x20150500u,
    0x201E0200u,
    0x20200200u,
    0x20210200u,
    0x20220200u,
    0x20230200u,
    0x20240200u,
    0x20310100u,
    0x20310200u,
    0x20310300u,
    0x20400100u,
    0x20400200u,
    0x20400300u,
    0x20410100u,
    0x20410200u,
    0x20410300u,
    0x30050100u,
    0x30050200u,
    0x30050300u,
    0x30050400u,
    0x30050500u,
    0x30050700u,
    0x30050A00u,
    0x30050B00u,
    0x30050C00u,
    0x30050E00u,
    0x30050F00u,
    0x33000200u,
    0x33020206u,
    0x330C0206u,
    0x33140206u,
    0x33140207u,
    0x33150206u,
    0x33150207u,
    0x33200100u,
    0x33200200u,
    0x33200201u,
    0x33200300u,
    0x40000100u,
    0x40000200u,
    0x40000500u,
    0x40000501u,
    0x40000502u,
    0x40002200u,
    0x40004200u,
    0x40006200u,
    0x40008200u,
    0x40010100u,
    0x40010200u,
    0x40020100u,
    0x40020200u,
    0x40030200u,
    0x40040100u,
    0x40040200u,
    0x40040201u,
    0x40040202u,
    0x40040203u,
    0x40070100u,
    0x40070200u,
    0x40070201u,
    0x40070202u,
    0x40070203u,
    0x40070204u,
    0x40070205u,
    0x40070206u,
    0x40070207u,
    0x40080200u,
    0x40090200u,
    0x400C0100u,
    0x400C0200u,
    0x400C0201u,
    0x400C0202u,
    0x400C0203u,
    0x400C0204u,
    0x400C0205u,
    0x40100200u,
    0x40110100u,
    0x40110200u,
    0x40110201u,
    0x40120200u,
    0x40130200u,
    0x40132200u,
    0x40140100u,
    0x40140200u,
    0x40140201u,
    0x40150100u,
    0x40150200u,
    0x40150201u,
    0x40152200u,
    0x40160100u,
    0x40160200u,
    0x40160201u,
    0x40170100u,
    0x40170200u,
    0x40170201u,
    0x401C0200u,
    0x401D0200u,
    0x41020200u,
    0x41030200u,
    0x41040200u,
    0x41050200u,
    0x41060200u,
    0x41060300u,
    0x41060400u,
    0x41070200u,
    0x41090200u,
    0x410B0200u,
    0x41110200u,
    0x41120200u,
    0x41122200u,
    0x41160100u,
    0x41160200u,
    0x41160201u,
    0x41162200u,
    0x43000000u,
    0x43000100u,
    0x43000200u,
    0x43000300u,
    0x43000400u,
    0x43000500u,
    0x43000600u,
    0x43000700u,
    0x43000800u,
    0x43000900u,
    0x43000A00u,
    0x44000100u,
    0x44000300u,
    0x44000301u,
    0x44000302u,
    0x44000303u,
    0x44000304u,
    0x44000305u,
    0x44000306u,
    0x44000307u,
    0x44000400u,
    0x44000500u,
    0x44010200u,
    0x60000000u,
    0x60000200u,
    0x80000100u,
    0x80000200u,
    0x80000201u,
    0x80000202u,
    0x80000203u,
    0x80000400u,
    0x80000500u,
    0x80010100u,
    0x80010200u,
    0xE0000000u,
    0xE0000200u,
    0xF1000100u,
    0xF1000200u,
    0xF1000300u,
    0xF1000400u,
    0xF1000500u,
    0xF1000600u,
    0xF1000700u,
    0xF1000E00u,
    0xF1000F00u,
    0xF1001100u,
    0xF1001200u,
    0xF1001300u,
    0xF1001400u,
    0xF1001500u,
    0xF1010100u,
    0xF1010200u,
    0xF1010300u,
    0xF2010100u,
    0xF2010200u,
    0xF2010201u,
    0xF2010300u,
    0xF2020100u,
    0xF2020200u,
    0xF2020201u,
    0xF2020300u,
    0xF2050100u,
    0xF2050200u,
    0xF2050201u,
    0xF2050300u,
    0xF2070100u,
    0xF2070200u,
    0xF2070300u,
    0xF2090100u,
    0xF2090200u,
    0xF2090201u,
    0xF2090300u,
    0xF3000100u,
    0xF3000200u,
    0xF3000201u,
    0xF3000300u,
    0xF3000400u,
    0xF3000401u,
    0xF3000402u,
    0xF3010100u,
    0xF3010200u,
    0xF3010201u,
    0xF3010300u,
    0xF3010400u,
    0xF3010401u,
    0xF3010402u,
    0xFFFE0000u,
    0xFFFE0001u,
    0xFFFF0200u,
};

static const nd_obj_meta_t k_sg698_get_meta[] = {
    { 0x0601u, 53u, 0x01u, 2u, 0x00u },
    { 0x0601u, 62u, 0x01u, 2u, 0x08u },
    { 0x0401u, 66u, 0x01u, 2u, 0x18u },
    { 0x0401u, 66u, 0x01u, 2u, 0x18u },
    { 0x0401u, 66u, 0x01u, 2u, 0x18u },
    { 0x0401u, 66u, 0x01u, 2u, 0x18u },
    { 0x0401u, 66u, 0x01u, 2u, 0x18u },
    { 0x0401u, 66u, 0x01u, 2u, 0x18u },
    { 0x0401u, 66u, 0x01u, 2u, 0x18u },
    { 0x0401u, 66u, 0x01u, 2u, 0x18u },
    { 0x0401u, 66u, 0x01u, 2u, 0x18u },
    { 0x0401u, 66u, 0x01u, 2u, 0x18u },
    { 0x0401u, 66u, 0x01u, 2u, 0x18u },
    { 0x0401u, 66u, 0x01u, 2u, 0x18u },
    { 0x0401u, 66u, 0x01u, 2u, 0x18u },
    { 0x0601u, 52u, 0x01u, 2u, 0x00u },
    { 0x0601u, 64u, 0x01u, 2u, 0x08u },
    { 0x0401u, 68u, 0x01u, 2u, 0x18u },
    { 0x0401u, 68u, 0x01u, 2u, 0x18u },
    { 0x0401u, 68u, 0x01u, 2u, 0x18u },
    { 0x0401u, 68u, 0x01u, 2u, 0x18u },
    { 0x0401u, 68u, 0x01u, 2u, 0x18u },
    { 0x0401u, 68u, 0x01u, 2u, 0x18u },
    { 0x0401u, 68u, 0x01u, 2u, 0x18u },
    { 0x0401u, 68u, 0x01u, 2u, 0x18u },
    { 0x0401u, 68u, 0x01u, 2u, 0x18u },
    { 0x0401u, 68u, 0x01u, 2u, 0x18u },
    { 0x0401u, 68u, 0x01u, 2u, 0x18u },
    { 0x0401u, 68u, 0x01u, 2u, 0x18u },
    { 0x0401u, 68u, 0x01u, 2u, 0x18u },
    { 0x0601u, 52u, 0x01u, 2u, 0x00u },
    { 0x0602u, 53u, 0x01u, 2u, 0x00u },
    { 0x0602u, 63u, 0x01u, 2u, 0x08u },
    { 0x0402u, 67u, 0x01u, 2u, 0x18u },
    { 0x0402u, 67u, 0x01u, 2u, 0x18u },
    { 0x0402u, 67u, 0x01u, 2u, 0x18u },
    { 0x0402u, 67u, 0x01u, 2u, 0x18u },
    { 0x0402u, 67u, 0x01u, 2u, 0x18u },
    { 0x0402u, 67u, 0x01u, 2u, 0x18u },
    { 0x0402u, 67u, 0x01u, 2u, 0x18u },
    { 0x0402u, 67u, 0x01u, 2u, 0x18u },
    { 0x0402u, 67u, 0x01u, 2u, 0x18u },
    { 0x0402u, 67u, 0x01u, 2u, 0x18u },
    { 0x0402u, 67u, 0x01u, 2u, 0x18u },
    { 0x0402u, 67u, 0x01u, 2u, 0x18u },
    { 0x0402u, 67u, 0x01u, 2u, 0x18u },
    { 0x0602u, 52u, 0x01u, 2u, 0x00u },
    { 0x0602u, 65u, 0x01u, 2u, 0x08u },
    { 0x0402u, 69u, 0x01u, 2u, 0x18u },
    { 0x0402u, 69u, 0x01u, 2u, 0x18u },
    { 0x0402u, 69u, 0x01u, 2u, 0x18u },
    { 0x0402u, 69u, 0x01u, 2u, 0x18u },
    { 0x0402u, 69u, 0x01u, 2u, 0x18u },
    { 0x0402u, 69u, 0x01u, 2u, 0x18u },
    { 0x0402u, 69u, 0x01u, 2u, 0x18u },
    { 0x0402u, 69u, 0x01u, 2u, 0x18u },
    { 0x0402u, 69u, 0x01u, 2u, 0x18u },
    { 0x0402u, 69u, 0x01u, 2u, 0x18u },
    { 0x0402u, 69u, 0x01u, 2u, 0x18u },
    { 0x0402u, 69u, 0x01u, 2u, 0x18u },
    { 0x0402u, 69u, 0x01u, 2u, 0x18u },
    { 0x0602u, 52u, 0x01u, 2u, 0x00u },
    { 0x068Eu, 53u, 0x01u, 2u, 0x00u },
    { 0x068Eu, 63u, 0x01u, 2u, 0x08u },
    { 0x048Eu, 67u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 67u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 67u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 67u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 67u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 67u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 67u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 67u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 67u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 67u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 67u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 67u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 67u, 0x01u, 2u, 0x18u },
    { 0x068Eu, 52u, 0x01u, 2u, 0x00u },
    { 0x068Eu, 65u, 0x01u, 2u, 0x08u },
    { 0x048Eu, 69u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 69u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 69u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 69u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 69u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 69u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 69u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 69u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 69u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 69u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 69u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 69u, 0x01u, 2u, 0x18u },
    { 0x048Eu, 69u, 0x01u, 2u, 0x18u },
    { 0x068Eu, 52u, 0x01u, 2u, 0x00u },
    { 0x0667u, 53u, 0x01u, 1u, 0x00u },
    { 0x0622u, 37u, 0x01u, 1u, 0x00u },
    { 0x0622u, 52u, 0x01u, 1u, 0x00u },
    { 0x0667u, 53u, 0x01u, 8u, 0x00u },
    { 0x06B3u, 56u, 0x01u, 8u, 0x00u },
    { 0x06B3u, 1u, 0x01u, 8u, 0x10u },
    { 0x06B3u, 52u, 0x01u, 8u, 0x00u },
    { 0x0667u, 53u, 0x01u, 8u, 0x00u },
    { 0x061Du, 57u, 0x01u, 8u, 0x00u },
    { 0x061Du, 3u, 0x01u, 8u, 0x10u },
    { 0x061Du, 52u, 0x01u, 8u, 0x00u },
    { 0x061Eu, 3u, 0x01u, 8u, 0x00u },
    { 0x0667u, 53u, 0x01u, 8u, 0x00u },
    { 0x0603u, 58u, 0x01u, 8u, 0x00u },
    { 0x0603u, 3u, 0x01u, 8u, 0x10u },
    { 0x0603u, 3u, 0x01u, 8u, 0x20u },
    { 0x0603u, 52u, 0x01u, 8u, 0x00u },
    { 0x0667u, 53u, 0x01u, 8u, 0x00u },
    { 0x0609u, 58u, 0x01u, 8u, 0x00u },
    { 0x0609u, 3u, 0x01u, 8u, 0x10u },
    { 0x0609u, 3u, 0x01u, 8u, 0x20u },
    { 0x0609u, 52u, 0x01u, 8u, 0x00u },
    { 0x0667u, 53u, 0x01u, 8u, 0x00u },
    { 0x0600u, 58u, 0x01u, 8u, 0x00u },
    { 0x0600u, 3u, 0x01u, 8u, 0x10u },
    { 0x0600u, 52u, 0x01u, 8u, 0x00u },
    { 0x0667u, 53u, 0x01u, 8u, 0x00u },
    { 0x0687u, 59u, 0x01u, 8u, 0x00u },
    { 0x0687u, 2u, 0x01u, 8u, 0x10u },
    { 0x0687u, 2u, 0x01u, 8u, 0x20u },
    { 0x0687u, 52u, 0x01u, 8u, 0x00u },
    { 0x0667u, 53u, 0x01u, 8u, 0x00u },
    { 0x063Au, 1u, 0x01u, 8u, 0x00u },
    { 0x063Au, 52u, 0x01u, 8u, 0x00u },
    { 0x0667u, 53u, 0x01u, 8u, 0x00u },
    { 0x06ACu, 2u, 0x01u, 8u, 0x00u },
    { 0x06ACu, 52u, 0x01u, 8u, 0x00u },
    { 0x0667u, 53u, 0x01u, 8u, 0x00u },
    { 0x06B4u, 1u, 0x01u, 8u, 0x00u },
    { 0x06B4u, 52u, 0x01u, 8u, 0x00u },
    { 0x0667u, 53u, 0x01u, 8u, 0x00u },
    { 0x066Eu, 4u, 0x01u, 8u, 0x00u },
    { 0x066Eu, 52u, 0x01u, 8u, 0x00u },
    { 0x0667u, 53u, 0x01u, 8u, 0x00u },
    { 0x06A2u, 60u, 0x01u, 8u, 0x00u },
    { 0x06A2u, 34u, 0x01u, 8u, 0x11u },
    { 0x06A2u, 34u, 0x01u, 8u, 0x22u },
    { 0x06A2u, 34u, 0x01u, 8u, 0x33u },
    { 0x06A2u, 34u, 0x01u, 8u, 0x44u },
    { 0x06A2u, 34u, 0x01u, 8u, 0x55u },
    { 0x06A2u, 34u, 0x01u, 8u, 0x66u },
    { 0x06A2u, 34u, 0x01u, 8u, 0x77u },
    { 0x06A2u, 52u, 0x01u, 8u, 0x00u },
    { 0x0667u, 53u, 0x01u, 8u, 0x00u },
    { 0x0699u, 48u, 0x01u, 8u, 0x00u },
    { 0x0699u, 52u, 0x01u, 8u, 0x00u },
    { 0x0698u, 48u, 0x01u, 8u, 0x00u },
    { 0x0635u, 54u, 0x01u, 8u, 0x00u },
    { 0x06A1u, 8u, 0x01u, 8u, 0x00u },
    { 0x06A1u, 8u, 0x01u, 8u, 0x00u },
    { 0x06A1u, 8u, 0x01u, 8u, 0x00u },
    { 0x0690u, 51u, 0x01u, 8u, 0x00u },
    { 0x0691u, 51u, 0x01u, 8u, 0x00u },
    { 0x0669u, 9u, 0x01u, 8u, 0x00u },
    { 0x0667u, 53u, 0x01u, 8u, 0x00u },
    { 0x0664u, 4u, 0x01u, 8u, 0x00u },
    { 0x0664u, 52u, 0x01u, 8u, 0x00u },
    { 0x0667u, 53u, 0x01u, 8u, 0x00u },
    { 0x0610u, 34u, 0x01u, 8u, 0x00u },
    { 0x0610u, 52u, 0x01u, 8u, 0x00u },
    { 0x0667u, 53u, 0x01u, 8u, 0x00u },
    { 0x0611u, 34u, 0x01u, 8u, 0x00u },
    { 0x0611u, 52u, 0x01u, 8u, 0x00u },
    { 0x0667u, 53u, 0x01u, 3u, 0x00u },
    { 0x068Fu, 30u, 0x01u, 3u, 0x00u },
    { 0x068Fu, 27u, 0x01u, 3u, 0x00u },
    { 0x068Fu, 1u, 0x01u, 3u, 0x00u },
    { 0x0634u, 24u, 0x01u, 3u, 0x00u },
    { 0x038Fu, 55u, 0x01u, 3u, 0x00u },
    { 0x061Fu, 28u, 0x01u, 3u, 0x00u },
    { 0x069Bu, 7u, 0x01u, 3u, 0x00u },
    { 0x068Fu, 23u, 0x01u, 3u, 0x00u },
    { 0x06B2u, 29u, 0x01u, 3u, 0x00u },
    { 0x069Cu, 7u, 0x01u, 3u, 0x00u },
    { 0x0669u, 9u, 0x01u, 3u, 0x00u },
    { 0x067Bu, 18u, 0x01u, 3u, 0x60u },
    { 0x0675u, 14u, 0x01u, 3u, 0x60u },
    { 0x067Eu, 12u, 0x01u, 3u, 0x60u },
    { 0x0670u, 33u, 0x01u, 3u, 0x70u },
    { 0x067Fu, 12u, 0x01u, 3u, 0x60u },
    { 0x0671u, 31u, 0x01u, 3u, 0x70u },
    { 0x0667u, 53u, 0x01u, 3u, 0x00u },
    { 0x069Du, 19u, 0x01u, 3u, 0x00u },
    { 0x069Du, 20u, 0x01u, 3u, 0x11u },
    { 0x0632u, 21u, 0x01u, 3u, 0x00u },
    { 0x0667u, 53u, 0x01u, 7u, 0x00u },
    { 0x06A1u, 8u, 0x01u, 7u, 0x00u },
    { 0x065Cu, 70u, 0x01u, 7u, 0x00u },
    { 0x065Cu, 1u, 0x01u, 7u, 0x10u },
    { 0x065Bu, 1u, 0x01u, 7u, 0x20u },
    { 0x0674u, 14u, 0x01u, 7u, 0x00u },
    { 0x0674u, 14u, 0x01u, 7u, 0x00u },
    { 0x066Du, 14u, 0x01u, 7u, 0x00u },
    { 0x066Du, 14u, 0x01u, 7u, 0x00u },
    { 0x0667u, 53u, 0x01u, 7u, 0x00u },
    { 0x0661u, 13u, 0x01u, 7u, 0x00u },
    { 0x0667u, 53u, 0x01u, 7u, 0x00u },
    { 0x0660u, 13u, 0x01u, 7u, 0x00u },
    { 0x06B5u, 55u, 0x01u, 9u, 0x00u },
    { 0x0667u, 53u, 0x01u, 7u, 0x00u },
    { 0x0677u, 71u, 0x01u, 7u, 0x00u },
    { 0x0677u, 31u, 0x01u, 7u, 0x10u },
    { 0x0678u, 31u, 0x01u, 7u, 0x20u },
    { 0x0679u, 12u, 0x01u, 7u, 0x30u },
    { 0x0667u, 53u, 0x01u, 7u, 0x00u },
    { 0x065Au, 72u, 0x01u, 7u, 0x00u },
    { 0x0659u, 0u, 0x01u, 7u, 0x10u },
    { 0x0656u, 1u, 0x01u, 7u, 0x20u },
    { 0x0657u, 1u, 0x01u, 7u, 0x30u },
    { 0x0658u, 1u, 0x01u, 7u, 0x40u },
    { 0x0628u, 0u, 0x01u, 7u, 0x50u },
    { 0x0688u, 0u, 0x01u, 7u, 0x60u },
    { 0x0655u, 0u, 0x01u, 7u, 0x70u },
    { 0x06B5u, 55u, 0x01u, 9u, 0x00u },
    { 0x06B5u, 55u, 0x01u, 9u, 0x00u },
    { 0x0667u, 53u, 0x01u, 7u, 0x00u },
    { 0x06A3u, 73u, 0x01u, 7u, 0x00u },
    { 0x06A3u, 0u, 0x01u, 7u, 0x11u },
    { 0x06A3u, 0u, 0x01u, 7u, 0x22u },
    { 0x06A3u, 0u, 0x01u, 7u, 0x33u },
    { 0x06A3u, 0u, 0x01u, 7u, 0x44u },
    { 0x06A3u, 0u, 0x01u, 7u, 0x55u },
    { 0x06B5u, 55u, 0x01u, 9u, 0x00u },
    { 0x0667u, 53u, 0x01u, 7u, 0x00u },
    { 0x064Cu, 78u, 0x01u, 7u, 0x00u },
    { 0x064Cu, 74u, 0x01u, 7u, 0x11u },
    { 0x06B5u, 55u, 0x01u, 9u, 0x00u },
    { 0x06B5u, 55u, 0x01u, 9u, 0x00u },
    { 0x066Au, 10u, 0x01u, 7u, 0x00u },
    { 0x0667u, 53u, 0x01u, 7u, 0x00u },
    { 0x0673u, 33u, 0x01u, 7u, 0x00u },
    { 0x06A4u, 75u, 0x01u, 7u, 0x11u },
    { 0x0667u, 53u, 0x01u, 7u, 0x00u },
    { 0x0673u, 33u, 0x01u, 7u, 0x00u },
    { 0x06A5u, 75u, 0x01u, 7u, 0x11u },
    { 0x0673u, 33u, 0x01u, 7u, 0x00u },
    { 0x0667u, 53u, 0x01u, 7u, 0x00u },
    { 0x0620u, 79u, 0x01u, 7u, 0x00u },
    { 0x0620u, 80u, 0x01u, 7u, 0x11u },
    { 0x0667u, 53u, 0x01u, 7u, 0x00u },
    { 0x0621u, 79u, 0x01u, 7u, 0x00u },
    { 0x0621u, 80u, 0x01u, 7u, 0x11u },
    { 0x06B5u, 55u, 0x01u, 9u, 0x00u },
    { 0x06B5u, 55u, 0x01u, 9u, 0x00u },
    { 0x06B5u, 55u, 0x01u, 9u, 0x00u },
    { 0x06B5u, 55u, 0x01u, 9u, 0x00u },
    { 0x06B5u, 55u, 0x01u, 9u, 0x00u },
    { 0x06B5u, 55u, 0x01u, 9u, 0x00u },
    { 0x06B5u, 55u, 0x01u, 9u, 0x00u },
    { 0x06B5u, 55u, 0x01u, 9u, 0x00u },
    { 0x06B5u, 55u, 0x01u, 9u, 0x00u },
    { 0x06B5u, 55u, 0x01u, 9u, 0x00u },
    { 0x06B5u, 55u, 0x01u, 9u, 0x00u },
    { 0x06B5u, 55u, 0x01u, 9u, 0x00u },
    { 0x06B5u, 55u, 0x01u, 9u, 0x00u },
    { 0x065Eu, 0u, 0x01u, 7u, 0x00u },
    { 0x066Bu, 11u, 0x01u, 7u, 0x00u },
    { 0x0667u, 53u, 0x01u, 7u, 0x00u },
    { 0x066Fu, 32u, 0x01u, 7u, 0x00u },
    { 0x060Du, 76u, 0x01u, 7u, 0x11u },
    { 0x066Fu, 32u, 0x01u, 7u, 0x00u },
    { 0x064Bu, 55u, 0x01u, 7u, 0x00u },
    { 0x0667u, 53u, 0x01u, 7u, 0x00u },
    { 0x064Bu, 55u, 0x01u, 7u, 0x00u },
    { 0x064Bu, 55u, 0x01u, 7u, 0x00u },
    { 0x064Bu, 55u, 0x01u, 7u, 0x00u },
    { 0x064Bu, 55u, 0x01u, 7u, 0x00u },
    { 0x064Bu, 55u, 0x01u, 7u, 0x00u },
    { 0x064Bu, 55u, 0x01u, 7u, 0x00u },
    { 0x064Bu, 55u, 0x01u, 7u, 0x00u },
    { 0x064Bu, 55u, 0x01u, 7u, 0x00u },
    { 0x064Bu, 55u, 0x01u, 7u, 0x00u },
    { 0x0667u, 53u, 0x01u, 7u, 0x00u },
    { 0x0614u, 77u, 0x01u, 7u, 0x00u },
    { 0x061Au, 1u, 0x01u, 7u, 0x10u },
    { 0x0615u, 1u, 0x01u, 7u, 0x20u },
    { 0x0615u, 1u, 0x01u, 7u, 0x30u },
    { 0x0616u, 49u, 0x01u, 7u, 0x40u },
    { 0x0618u, 50u, 0x01u, 7u, 0x50u },
    { 0x061Cu, 4u, 0x01u, 7u, 0x60u },
    { 0x0617u, 55u, 0x01u, 7u, 0x70u },
    { 0x060Fu, 0u, 0x01u, 7u, 0x00u },
    { 0x0619u, 7u, 0x01u, 7u, 0x00u },
    { 0x0368u, 55u, 0x01u, 7u, 0x00u },
    { 0x0613u, 55u, 0x01u, 5u, 0x00u },
    { 0x0613u, 61u, 0x01u, 5u, 0x00u },
    { 0x0667u, 53u, 0x01u, 0u, 0x00u },
    { 0x064Eu, 36u, 0x01u, 0u, 0x00u },
    { 0x064Eu, 4u, 0x01u, 0u, 0x10u },
    { 0x064Du, 1u, 0x01u, 0u, 0x20u },
    { 0x0608u, 35u, 0x01u, 0u, 0x30u },
    { 0x0608u, 35u, 0x01u, 0u, 0x00u },
    { 0x0612u, 35u, 0x01u, 0u, 0x00u },
    { 0x0667u, 53u, 0x01u, 0u, 0x00u },
    { 0x0696u, 7u, 0x01u, 0u, 0x00u },
    { 0x0663u, 55u, 0x01u, 5u, 0x00u },
    { 0x0663u, 61u, 0x01u, 5u, 0x00u },
    { 0x0667u, 53u, 0x01u, 6u, 0x00u },
    { 0x062Cu, 15u, 0x01u, 6u, 0x00u },
    { 0x062Eu, 15u, 0x01u, 6u, 0x00u },
    { 0x0672u, 16u, 0x01u, 6u, 0x00u },
    { 0x06AAu, 4u, 0x01u, 6u, 0x00u },
    { 0x06A9u, 4u, 0x01u, 6u, 0x00u },
    { 0x06A8u, 45u, 0x01u, 6u, 0x00u },
    { 0x0676u, 4u, 0x01u, 6u, 0x00u },
    { 0x064Fu, 4u, 0x01u, 6u, 0x00u },
    { 0x060Au, 0u, 0x01u, 6u, 0x00u },
    { 0x06ADu, 13u, 0x01u, 6u, 0x00u },
    { 0x060Eu, 4u, 0x01u, 6u, 0x00u },
    { 0x06AEu, 4u, 0x01u, 6u, 0x00u },
    { 0x06AFu, 46u, 0x01u, 6u, 0x00u },
    { 0x0667u, 53u, 0x01u, 6u, 0x00u },
    { 0x067Du, 7u, 0x01u, 6u, 0x00u },
    { 0x067Cu, 47u, 0x01u, 6u, 0x00u },
    { 0x0667u, 53u, 0x01u, 6u, 0x00u },
    { 0x06A0u, 39u, 0x01u, 6u, 0x00u },
    { 0x06A0u, 38u, 0x01u, 6u, 0x10u },
    { 0x06A0u, 0u, 0x01u, 6u, 0x00u },
    { 0x0667u, 53u, 0x01u, 6u, 0x00u },
    { 0x0651u, 39u, 0x01u, 6u, 0x00u },
    { 0x0651u, 38u, 0x01u, 6u, 0x10u },
    { 0x0651u, 0u, 0x01u, 6u, 0x00u },
    { 0x0667u, 53u, 0x01u, 6u, 0x00u },
    { 0x0695u, 41u, 0x01u, 6u, 0x00u },
    { 0x0695u, 40u, 0x01u, 6u, 0x10u },
    { 0x0695u, 0u, 0x01u, 6u, 0x00u },
    { 0x0667u, 53u, 0x01u, 6u, 0x00u },
    { 0x0666u, 42u, 0x01u, 6u, 0x00u },
    { 0x0666u, 0u, 0x01u, 6u, 0x00u },
    { 0x0667u, 53u, 0x01u, 6u, 0x00u },
    { 0x0686u, 39u, 0x01u, 6u, 0x00u },
    { 0x0686u, 38u, 0x01u, 6u, 0x10u },
    { 0x0686u, 0u, 0x01u, 6u, 0x00u },
    { 0x0667u, 53u, 0x01u, 6u, 0x00u },
    { 0x060Cu, 43u, 0x01u, 6u, 0x00u },
    { 0x060Cu, 44u, 0x01u, 6u, 0x10u },
    { 0x060Bu, 1u, 0x01u, 6u, 0x00u },
    { 0x0624u, 76u, 0x01u, 6u, 0x00u },
    { 0x0624u, 0u, 0x01u, 6u, 0x10u },
    { 0x0624u, 0u, 0x01u, 6u, 0x20u },
    { 0x0667u, 53u, 0x01u, 6u, 0x00u },
    { 0x0653u, 43u, 0x01u, 6u, 0x00u },
    { 0x0653u, 44u, 0x01u, 6u, 0x10u },
    { 0x0652u, 1u, 0x01u, 6u, 0x00u },
    { 0x0624u, 76u, 0x01u, 6u, 0x00u },
    { 0x0624u, 0u, 0x01u, 6u, 0x10u },
    { 0x0624u, 0u, 0x01u, 6u, 0x20u },
    { 0x067Au, 17u, 0x01u, 6u, 0x00u },
    { 0x065Fu, 17u, 0x01u, 6u, 0x10u },
    { 0x069Eu, 4u, 0x01u, 6u, 0x00u },
};

_Static_assert(sizeof(k_sg698_get_keys) == sizeof(k_sg698_get_meta) / sizeof(nd_obj_meta_t) * sizeof(uint32_t), "table length mismatch");
_Static_assert(sizeof(k_sg698_get_keys) / sizeof(k_sg698_get_keys[0]) == sizeof(k_sg698_get_meta) / sizeof(k_sg698_get_meta[0]), "key/meta length mismatch");

/* index policy: 1 = any index, 2 = open (index > row), 0 = DAR */
typedef struct {
    uint32_t key;
    uint16_t meta;
    uint8_t dar;
    uint8_t flags;
} nd_sg698_group_t;

static const nd_sg698_group_t k_sg698_get_groups[] = {
    { 0x000001u, 0u, 6u, 1u },
    { 0x000002u, 0u, 4u, 0u },
    { 0x000003u, 15u, 6u, 1u },
    { 0x000004u, 0u, 4u, 0u },
    { 0x000005u, 30u, 6u, 1u },
    { 0x001001u, 31u, 6u, 1u },
    { 0x001002u, 0u, 4u, 0u },
    { 0x001003u, 46u, 6u, 1u },
    { 0x001004u, 0u, 4u, 0u },
    { 0x001005u, 61u, 6u, 1u },
    { 0x002001u, 62u, 6u, 1u },
    { 0x002002u, 0u, 4u, 0u },
    { 0x002003u, 77u, 6u, 1u },
    { 0x002004u, 0u, 4u, 0u },
    { 0x002005u, 92u, 6u, 1u },
    { 0x110001u, 93u, 6u, 1u },
    { 0x110002u, 94u, 6u, 1u },
    { 0x110003u, 95u, 6u, 1u },
    { 0x200001u, 96u, 6u, 1u },
    { 0x200002u, 0u, 6u, 0u },
    { 0x200003u, 99u, 6u, 1u },
    { 0x200101u, 100u, 6u, 1u },
    { 0x200102u, 0u, 6u, 0u },
    { 0x200103u, 103u, 6u, 1u },
    { 0x200104u, 104u, 6u, 1u },
    { 0x200401u, 105u, 6u, 1u },
    { 0x200402u, 0u, 6u, 0u },
    { 0x200403u, 109u, 6u, 1u },
    { 0x200601u, 110u, 6u, 1u },
    { 0x200602u, 0u, 6u, 0u },
    { 0x200603u, 114u, 6u, 1u },
    { 0x200701u, 115u, 6u, 1u },
    { 0x200702u, 0u, 6u, 0u },
    { 0x200703u, 118u, 6u, 1u },
    { 0x200A01u, 119u, 6u, 1u },
    { 0x200A02u, 0u, 6u, 0u },
    { 0x200A03u, 123u, 6u, 1u },
    { 0x200F01u, 124u, 6u, 1u },
    { 0x200F02u, 125u, 6u, 1u },
    { 0x200F03u, 126u, 6u, 1u },
    { 0x201001u, 127u, 6u, 1u },
    { 0x201002u, 128u, 6u, 1u },
    { 0x201003u, 129u, 6u, 1u },
    { 0x201101u, 130u, 6u, 1u },
    { 0x201102u, 131u, 6u, 1u },
    { 0x201103u, 132u, 6u, 1u },
    { 0x201301u, 133u, 6u, 1u },
    { 0x201302u, 134u, 6u, 1u },
    { 0x201303u, 135u, 6u, 1u },
    { 0x201401u, 136u, 6u, 1u },
    { 0x201402u, 0u, 6u, 0u },
    { 0x201403u, 145u, 6u, 1u },
    { 0x201501u, 146u, 6u, 1u },
    { 0x201502u, 147u, 6u, 1u },
    { 0x201503u, 148u, 6u, 1u },
    { 0x201504u, 149u, 6u, 1u },
    { 0x201505u, 150u, 6u, 1u },
    { 0x201E02u, 151u, 6u, 1u },
    { 0x202002u, 152u, 6u, 1u },
    { 0x202102u, 153u, 6u, 1u },
    { 0x202202u, 154u, 6u, 1u },
    { 0x202302u, 155u, 6u, 1u },
    { 0x202402u, 156u, 6u, 1u },
    { 0x203101u, 157u, 6u, 1u },
    { 0x203102u, 158u, 6u, 1u },
    { 0x203103u, 159u, 6u, 1u },
    { 0x204001u, 160u, 6u, 1u },
    { 0x204002u, 161u, 6u, 1u },
    { 0x204003u, 162u, 6u, 1u },
    { 0x204101u, 163u, 6u, 1u },
    { 0x204102u, 164u, 6u, 1u },
    { 0x204103u, 165u, 6u, 1u },
    { 0x300501u, 166u, 6u, 1u },
    { 0x300502u, 167u, 6u, 1u },
    { 0x300503u, 168u, 6u, 1u },
    { 0x300504u, 169u, 6u, 1u },
    { 0x300505u, 170u, 6u, 1u },
    { 0x300507u, 171u, 3u, 1u },
    { 0x30050Au, 172u, 6u, 1u },
    { 0x30050Bu, 173u, 6u, 1u },
    { 0x30050Cu, 174u, 6u, 1u },
    { 0x30050Eu, 175u, 6u, 1u },
    { 0x30050Fu, 176u, 6u, 1u },
    { 0x330002u, 177u, 6u, 1u },
    { 0x330202u, 178u, 6u, 1u },
    { 0x330C02u, 179u, 6u, 1u },
    { 0x331402u, 0u, 6u, 0u },
    { 0x331502u, 0u, 6u, 0u },
    { 0x332001u, 184u, 6u, 1u },
    { 0x332002u, 186u, 6u, 2u },
    { 0x332003u, 187u, 6u, 1u },
    { 0x400001u, 188u, 6u, 1u },
    { 0x400002u, 189u, 6u, 1u },
    { 0x400005u, 0u, 6u, 0u },
    { 0x400022u, 193u, 6u, 1u },
    { 0x400042u, 194u, 6u, 1u },
    { 0x400062u, 195u, 6u, 1u },
    { 0x400082u, 196u, 6u, 1u },
    { 0x400101u, 197u, 6u, 1u },
    { 0x400102u, 198u, 6u, 1u },
    { 0x400201u, 199u, 6u, 1u },
    { 0x400202u, 200u, 6u, 1u },
    { 0x400302u, 201u, 6u, 1u },
    { 0x400401u, 202u, 6u, 1u },
    { 0x400402u, 0u, 6u, 0u },
    { 0x400701u, 207u, 6u, 1u },
    { 0x400702u, 0u, 6u, 0u },
    { 0x400802u, 216u, 6u, 1u },
    { 0x400902u, 217u, 6u, 1u },
    { 0x400C01u, 218u, 6u, 1u },
    { 0x400C02u, 0u, 6u, 0u },
    { 0x401002u, 225u, 6u, 1u },
    { 0x401101u, 226u, 6u, 1u },
    { 0x401102u, 228u, 6u, 2u },
    { 0x401202u, 229u, 6u, 1u },
    { 0x401302u, 230u, 6u, 1u },
    { 0x401322u, 231u, 6u, 1u },
    { 0x401401u, 232u, 6u, 1u },
    { 0x401402u, 234u, 6u, 2u },
    { 0x401501u, 235u, 6u, 1u },
    { 0x401502u, 237u, 6u, 2u },
    { 0x401522u, 238u, 6u, 1u },
    { 0x401601u, 239u, 6u, 1u },
    { 0x401602u, 241u, 6u, 2u },
    { 0x401701u, 242u, 6u, 1u },
    { 0x401702u, 244u, 6u, 2u },
    { 0x401C02u, 245u, 6u, 1u },
    { 0x401D02u, 246u, 6u, 1u },
    { 0x410202u, 247u, 6u, 1u },
    { 0x410302u, 248u, 6u, 1u },
    { 0x410402u, 249u, 6u, 1u },
    { 0x410502u, 250u, 6u, 1u },
    { 0x410602u, 251u, 6u, 1u },
    { 0x410603u, 252u, 6u, 1u },
    { 0x410604u, 253u, 6u, 1u },
    { 0x410702u, 254u, 6u, 1u },
    { 0x410902u, 255u, 6u, 1u },
    { 0x410B02u, 256u, 6u, 1u },
    { 0x411102u, 257u, 6u, 1u },
    { 0x411202u, 258u, 6u, 1u },
    { 0x411222u, 259u, 6u, 1u },
    { 0x411601u, 260u, 6u, 1u },
    { 0x411602u, 0u, 6u, 0u },
    { 0x411622u, 263u, 6u, 1u },
    { 0x430000u, 264u, 6u, 1u },
    { 0x430001u, 265u, 6u, 1u },
    { 0x430002u, 266u, 6u, 1u },
    { 0x430003u, 267u, 6u, 1u },
    { 0x430004u, 268u, 6u, 1u },
    { 0x430005u, 269u, 6u, 1u },
    { 0x430006u, 270u, 6u, 1u },
    { 0x430007u, 271u, 6u, 1u },
    { 0x430008u, 272u, 6u, 1u },
    { 0x430009u, 273u, 6u, 1u },
    { 0x43000Au, 274u, 6u, 1u },
    { 0x440001u, 275u, 6u, 1u },
    { 0x440003u, 0u, 6u, 0u },
    { 0x440004u, 284u, 6u, 1u },
    { 0x440005u, 285u, 6u, 1u },
    { 0x440102u, 286u, 3u, 1u },
    { 0x600000u, 287u, 6u, 1u },
    { 0x600002u, 288u, 6u, 1u },
    { 0x800001u, 289u, 6u, 1u },
    { 0x800002u, 293u, 6u, 2u },
    { 0x800004u, 294u, 6u, 1u },
    { 0x800005u, 295u, 6u, 1u },
    { 0x800101u, 296u, 6u, 1u },
    { 0x800102u, 297u, 6u, 1u },
    { 0xE00000u, 298u, 6u, 1u },
    { 0xE00002u, 299u, 6u, 1u },
    { 0xF10001u, 300u, 6u, 1u },
    { 0xF10002u, 301u, 6u, 1u },
    { 0xF10003u, 302u, 6u, 1u },
    { 0xF10004u, 303u, 6u, 1u },
    { 0xF10005u, 304u, 6u, 1u },
    { 0xF10006u, 305u, 6u, 1u },
    { 0xF10007u, 306u, 6u, 1u },
    { 0xF1000Eu, 307u, 6u, 1u },
    { 0xF1000Fu, 308u, 6u, 1u },
    { 0xF10011u, 309u, 6u, 1u },
    { 0xF10012u, 310u, 6u, 1u },
    { 0xF10013u, 311u, 6u, 1u },
    { 0xF10014u, 312u, 6u, 1u },
    { 0xF10015u, 313u, 6u, 1u },
    { 0xF10101u, 314u, 6u, 1u },
    { 0xF10102u, 315u, 6u, 1u },
    { 0xF10103u, 316u, 6u, 1u },
    { 0xF20101u, 317u, 6u, 1u },
    { 0xF20102u, 0u, 6u, 0u },
    { 0xF20103u, 320u, 6u, 1u },
    { 0xF20201u, 321u, 6u, 1u },
    { 0xF20202u, 0u, 6u, 0u },
    { 0xF20203u, 324u, 6u, 1u },
    { 0xF20501u, 325u, 6u, 1u },
    { 0xF20502u, 0u, 6u, 0u },
    { 0xF20503u, 328u, 6u, 1u },
    { 0xF20701u, 329u, 6u, 1u },
    { 0xF20702u, 330u, 6u, 1u },
    { 0xF20703u, 331u, 6u, 1u },
    { 0xF20901u, 332u, 6u, 1u },
    { 0xF20902u, 0u, 6u, 0u },
    { 0xF20903u, 335u, 6u, 1u },
    { 0xF30001u, 336u, 6u, 1u },
    { 0xF30002u, 338u, 6u, 2u },
    { 0xF30003u, 339u, 6u, 1u },
    { 0xF30004u, 0u, 6u, 0u },
    { 0xF30101u, 343u, 6u, 1u },
    { 0xF30102u, 345u, 6u, 2u },
    { 0xF30103u, 346u, 6u, 1u },
    { 0xF30104u, 0u, 6u, 0u },
    { 0xFFFE00u, 0u, 6u, 0u },
    { 0xFFFF02u, 352u, 6u, 1u },
};


static const uint8_t k_sg698_get_dar[16] = {
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
};
static const uint8_t k_sg698_get_mask[16] = {
    0x1f, 0x1f, 0x1f, 0x1f, 0xff, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f,
};

static const uint8_t k_sg698_set_dar[16] = {
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
};
static const uint8_t k_sg698_set_mask[16] = {
    0x1f, 0x1f, 0x1f, 0x1f, 0xff, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f,
};

static const uint8_t k_sg698_action_dar[16] = {
    3, 3, 3, 3, 4, 4, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
};
static const uint8_t k_sg698_action_mask[16] = {
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
};

typedef struct {
    uint8_t access;
    uint8_t class_id;
    uint8_t attr;
    uint8_t dar;
    nd_obj_meta_t meta;
} nd_sg698_fallback_t;

static const nd_sg698_fallback_t k_sg698_fallbacks[] = {
    { 2u, 3u, 0x01u, 3u, { 0x0330u, 98u, 0x04u, 6u, 0x00u } },
    { 2u, 3u, 0x04u, 3u, { 0x032Fu, 55u, 0x04u, 6u, 0x00u } },
    { 2u, 3u, 0x05u, 3u, { 0x032Fu, 55u, 0x04u, 6u, 0x00u } },
    { 2u, 5u, 0x03u, 4u, { 0x043Cu, 1u, 0x04u, 6u, 0x00u } },
    { 2u, 5u, 0x04u, 4u, { 0x043Bu, 106u, 0x04u, 6u, 0x00u } },
    { 2u, 5u, 0x05u, 4u, { 0x043Bu, 20u, 0x04u, 6u, 0x00u } },
    { 2u, 5u, 0x07u, 4u, { 0x043Bu, 81u, 0x04u, 6u, 0x00u } },
    { 2u, 5u, 0x08u, 4u, { 0x043Bu, 9u, 0x04u, 6u, 0x00u } },
    { 0u, 1u, 0x00u, 6u, { 0x0622u, 55u, 0x01u, 1u, 0x00u } },
    { 0u, 3u, 0x01u, 6u, { 0x0667u, 53u, 0x01u, 3u, 0x00u } },
    { 0u, 3u, 0x02u, 3u, { 0x038Fu, 55u, 0x01u, 3u, 0x00u } },
    { 0u, 3u, 0x03u, 6u, { 0x068Fu, 30u, 0x01u, 3u, 0x00u } },
    { 0u, 3u, 0x04u, 6u, { 0x068Fu, 1u, 0x01u, 3u, 0x00u } },
    { 0u, 3u, 0x05u, 6u, { 0x068Fu, 1u, 0x01u, 3u, 0x00u } },
    { 0u, 3u, 0x06u, 6u, { 0x0634u, 24u, 0x01u, 3u, 0x00u } },
    { 0u, 3u, 0x07u, 6u, { 0x061Fu, 25u, 0x01u, 3u, 0x00u } },
    { 0u, 3u, 0x08u, 6u, { 0x069Bu, 7u, 0x01u, 3u, 0x00u } },
    { 0u, 3u, 0x09u, 6u, { 0x068Fu, 23u, 0x01u, 3u, 0x00u } },
    { 0u, 3u, 0x0Au, 6u, { 0x06B2u, 26u, 0x01u, 3u, 0x00u } },
    { 0u, 3u, 0x0Bu, 6u, { 0x069Cu, 7u, 0x01u, 3u, 0x00u } },
    { 0u, 3u, 0x1Du, 6u, { 0x068Fu, 55u, 0x01u, 3u, 0x00u } },
    { 0u, 5u, 0x00u, 6u, { 0x068Fu, 55u, 0x01u, 4u, 0x00u } },
    { 0u, 5u, 0x01u, 6u, { 0x068Fu, 53u, 0x01u, 4u, 0x00u } },
    { 0u, 5u, 0x02u, 3u, { 0x038Fu, 55u, 0x01u, 4u, 0x00u } },
    { 0u, 5u, 0x03u, 6u, { 0x068Fu, 81u, 0x01u, 4u, 0x00u } },
    { 0u, 7u, 0x00u, 6u, { 0x0605u, 55u, 0x01u, 5u, 0x00u } },
    { 1u, 2u, 0x00u, 3u, { 0x0398u, 55u, 0x02u, 6u, 0x00u } },
    { 1u, 3u, 0x03u, 3u, { 0x0333u, 55u, 0x02u, 6u, 0x00u } },
    { 1u, 3u, 0x06u, 3u, { 0x0334u, 24u, 0x02u, 6u, 0x00u } },
    { 1u, 3u, 0x08u, 3u, { 0x039Bu, 7u, 0x02u, 6u, 0x00u } },
    { 1u, 3u, 0x0Bu, 3u, { 0x039Cu, 7u, 0x02u, 6u, 0x00u } },
};
_Static_assert(sizeof(k_sg698_fallbacks) / sizeof(k_sg698_fallbacks[0]) > 0, "fallback table empty");

static int sg698_bsearch(const uint32_t *keys, uint16_t count,
                         uint32_t key)
{
    uint16_t low = 0;
    uint16_t high = count;
    while (low < high) {
        uint16_t mid = (uint16_t)((low + high) / 2);
        if (keys[mid] < key) {
            low = (uint16_t)(mid + 1);
        } else {
            high = mid;
        }
    }
    return (low < count && keys[low] == key) ? (int)low : -1;
}

static int sg698_group(const nd_sg698_group_t *groups, uint16_t count,
                       uint32_t key)
{
    uint16_t low = 0;
    uint16_t high = count;
    while (low < high) {
        uint16_t mid = (uint16_t)((low + high) / 2);
        if (groups[mid].key < key) {
            low = (uint16_t)(mid + 1);
        } else {
            high = mid;
        }
    }
    return (low < count && groups[low].key == key) ? (int)low : -1;
}

typedef int (*nd_sg698_get_fn)(void *ctx, const nd_obj_row_t *row,
        const nd_dl698_object_req_t *req, nd_dl698_object_rsp_t *rsp);

/* A table, not a switch: a switch lets LTO inline every family into
 * the dispatcher and duplicates the handler bodies. */
static const nd_sg698_get_fn
    k_sg698_get_handlers[ND_OBJ_KIND_COUNT] = {
    [ND_OBJ_KIND_CONTROL] = nd_obj_get_control,
    [ND_OBJ_KIND_DEMAND] = nd_obj_get_demand,
    [ND_OBJ_KIND_ENERGY] = nd_obj_get_energy,
    [ND_OBJ_KIND_EVENT] = nd_obj_get_event,
    [ND_OBJ_KIND_FREEZE] = nd_obj_get_frozen,
    [ND_OBJ_KIND_MONITOR] = nd_obj_get_monitor,
    [ND_OBJ_KIND_OTHER] = nd_obj_get_other,
    [ND_OBJ_KIND_PARAM] = nd_obj_get_parameter,
    [ND_OBJ_KIND_VARIABLE] = nd_obj_get_variable,
    [ND_OBJ_KIND_CUSTOM] = nd_obj_get_parameter_general,
};

/* The legacy switches matched a masked attribute; the row keeps the
 * catalog attribute and index, never the wire bytes. */
static int sg698_call(void *ctx, const nd_obj_meta_t *meta,
                      uint8_t attr, const nd_dl698_object_req_t *req,
                      nd_dl698_object_rsp_t *rsp)
{
    nd_obj_row_t row;
    if (req->access > 2 ||
        (meta->perm_sec & (uint8_t)(1u << req->access)) == 0) {
        return -DAR_RW_REJECT;
    }
    row.src_a = (uint16_t)(meta->arg_or_fn & 0xFFu);
    row.src_b = (meta->sub_id & 0x08u)
                    ? ND_OBJ_SRC_RATE_INDEX
                    : (uint8_t)(meta->sub_id & 0x07u);
    row.src_c = 0;
    row.attr = attr;
    row.index = (uint8_t)(meta->sub_id >> 4);
    row.kind = meta->kind;
    row.format = meta->wire_type;
    row.access = req->access;
    row.dar = (uint8_t)(meta->arg_or_fn >> 8);
    if (meta->kind >= ND_OBJ_KIND_COUNT
        || k_sg698_get_handlers[meta->kind] == NULL) {
        return -(int)row.dar;
    }
    return k_sg698_get_handlers[meta->kind](ctx, &row, req, rsp);
}

typedef int (*nd_sg698_custom_fn)(void *ctx,
        const nd_dl698_object_req_t *req, nd_dl698_object_rsp_t *rsp);
static int sg698_action_2_variable(void *ctx,
        const nd_dl698_object_req_t *req, nd_dl698_object_rsp_t *rsp)
{
    return ACTION_2_Variable(ctx, req->oad, (uint8_t *)req->data, rsp);
}
static int sg698_action_3_event(void *ctx,
        const nd_dl698_object_req_t *req, nd_dl698_object_rsp_t *rsp)
{
    return ACTION_3_Event(ctx, req->oad, (uint8_t *)req->data, rsp);
}
static int sg698_action_4_parameter(void *ctx,
        const nd_dl698_object_req_t *req, nd_dl698_object_rsp_t *rsp)
{
    return ACTION_4_Parameter(ctx, req->oad, (uint8_t *)req->data, rsp);
}
static int sg698_action_5_frozen(void *ctx,
        const nd_dl698_object_req_t *req, nd_dl698_object_rsp_t *rsp)
{
    return ACTION_5_Frozen(ctx, req->oad, (uint8_t *)req->data, rsp);
}
static int sg698_action_8_control(void *ctx,
        const nd_dl698_object_req_t *req, nd_dl698_object_rsp_t *rsp)
{
    return ACTION_8_Parameter(ctx, req->oad, (uint8_t *)req->data, rsp);
}
static int sg698_action_f_other(void *ctx,
        const nd_dl698_object_req_t *req, nd_dl698_object_rsp_t *rsp)
{
    return ACTION_F_Other(ctx, req->oad, rsp);
}
static int sg698_set_2_variable(void *ctx,
        const nd_dl698_object_req_t *req, nd_dl698_object_rsp_t *rsp)
{
    return SET_2_Variable(ctx, req->oad, (uint8_t *)req->data, rsp);
}
static int sg698_set_3_event(void *ctx,
        const nd_dl698_object_req_t *req, nd_dl698_object_rsp_t *rsp)
{
    return SET_3_Event(ctx, req->oad, (uint8_t *)req->data, rsp);
}
static int sg698_set_4_parameter(void *ctx,
        const nd_dl698_object_req_t *req, nd_dl698_object_rsp_t *rsp)
{
    return SET_4_Parameter(ctx, req->oad, (uint8_t *)req->data, req->data_len, rsp);
}
static int sg698_set_5_frozen(void *ctx,
        const nd_dl698_object_req_t *req, nd_dl698_object_rsp_t *rsp)
{
    return SET_5_Frozen(ctx, req->oad, (uint8_t *)req->data, rsp);
}
static int sg698_set_8_control(void *ctx,
        const nd_dl698_object_req_t *req, nd_dl698_object_rsp_t *rsp)
{
    return SET_8_Control(ctx, req->oad, (uint8_t *)req->data, rsp);
}
static int sg698_set_f_other(void *ctx,
        const nd_dl698_object_req_t *req, nd_dl698_object_rsp_t *rsp)
{
    return SET_f_Other(ctx, req->oad, (uint8_t *)req->data, rsp);
}

static const nd_sg698_custom_fn k_sg698_custom[3][16] = {
    { NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL },
    { NULL, NULL, sg698_set_2_variable, sg698_set_3_event, sg698_set_4_parameter, sg698_set_5_frozen, NULL, NULL, sg698_set_8_control, NULL, NULL, NULL, NULL, NULL, NULL, sg698_set_f_other },
    { NULL, NULL, sg698_action_2_variable, sg698_action_3_event, sg698_action_4_parameter, sg698_action_5_frozen, NULL, NULL, sg698_action_8_control, NULL, NULL, NULL, NULL, NULL, NULL, sg698_action_f_other },
};

typedef struct {
    const uint32_t *keys;
    const nd_obj_meta_t *meta;
    const nd_sg698_group_t *groups;
    const uint8_t *dar;
    const uint8_t *mask;
    uint16_t count;
    uint16_t group_count;
} nd_sg698_table_t;

static const nd_sg698_table_t k_sg698_tables[3] = {
    { k_sg698_get_keys, k_sg698_get_meta, k_sg698_get_groups, k_sg698_get_dar, k_sg698_get_mask, 353u, 212u },
    { NULL, NULL, NULL, k_sg698_set_dar, k_sg698_set_mask, 0u, 0u },
    { NULL, NULL, NULL, k_sg698_action_dar, k_sg698_action_mask, 0u, 0u },
};

int nd_sg698_dispatch(void *ctx, const nd_dl698_object_req_t *req,
                      nd_dl698_object_rsp_t *rsp)
{
    const nd_sg698_table_t *table;
    uint8_t access = req->access;
    uint8_t cls;
    uint8_t attr;
    uint32_t key;
    int hit;

    if (access > 2) {
        return -DAR_RW_REJECT;
    }
    table = &k_sg698_tables[access];
    cls = (uint8_t)(req->oid >> 12);
    if (access != ND_DL698_ACCESS_GET) {
        nd_sg698_custom_fn handler = k_sg698_custom[access][cls];
        if (handler == NULL) {
            return -(int)table->dar[cls];
        }
        return handler(ctx, req, rsp);
    }
    attr = (uint8_t)((req->oad >> 8) & table->mask[cls]);
    key = ((uint32_t)req->oid << 16) | ((uint32_t)attr << 8)
          | (req->oad & 0xFFu);
    hit = sg698_bsearch(table->keys, table->count, key);
    if (hit >= 0) {
        return sg698_call(ctx, &table->meta[hit], attr, req, rsp);
    }
    hit = sg698_group(table->groups, table->group_count,
                      ((uint32_t)req->oid << 8) | attr);
    if (hit >= 0) {
        const nd_sg698_group_t *group = &table->groups[hit];
        if (group->flags == 0) {
            return -(int)group->dar;
        }
        return sg698_call(ctx, &table->meta[group->meta], attr, req,
                          rsp);
    }
    /* A key miss inside a known OI is the legacy attribute default. */
    hit = sg698_bsearch(table->keys, table->count,
                        (uint32_t)req->oid << 16);
    if (hit >= 0) {
        return -(int)table->dar[cls];
    }
    {
        uint16_t slot;
        uint16_t count = (uint16_t)(sizeof(k_sg698_fallbacks)
                                   / sizeof(k_sg698_fallbacks[0]));
        for (slot = 0; slot < count; slot++) {
            const nd_sg698_fallback_t *entry = &k_sg698_fallbacks[slot];
            if (entry->access == access && entry->class_id == cls
                && entry->attr == attr) {
                return sg698_call(ctx, &entry->meta, attr, req, rsp);
            }
        }
    }
    return -(int)table->dar[cls];
}

/* Internal typed read used by the 645/event adapters in place of the
 * retired generic map lookup. */
int nd_sg698_read_oad(void *ctx, uint32_t oad, uint8_t *buf,
                      uint16_t capacity)
{
    nd_dl698_object_req_t req;
    nd_dl698_object_rsp_t rsp;

    req.oad = oad;
    req.oid = (uint16_t)(oad >> 16);
    req.data = buf;
    req.data_len = 0;
    req.access = ND_DL698_ACCESS_GET;
    req.selector = 0;
    req.channel = 0;
    req.sa = 0;
    req.ca = 0xFF;
    req.security_choice = 0;
    req.verification_choice = 0;
    req.time_tag_valid = 0;
    req.no_context = 1;
    rsp.req = &req;
    rsp.data = buf;
    rsp.capacity = capacity;
    rsp.length = 0;
    rsp.dar = DAR_SUCCESS;
    rsp.no_reply = 0;
    return nd_sg698_dispatch(ctx, &req, &rsp);
}
