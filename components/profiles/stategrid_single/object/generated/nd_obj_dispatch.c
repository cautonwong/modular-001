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

static const uint16_t k_sg698_meta_arg[] = {
    0x0601u, 0x0601u, 0x0401u, 0x0401u, 0x0401u, 0x0401u, 0x0401u, 0x0401u, 0x0401u, 0x0401u, 0x0401u, 0x0401u,
    0x0401u, 0x0401u, 0x0401u, 0x0601u, 0x0601u, 0x0401u, 0x0401u, 0x0401u, 0x0401u, 0x0401u, 0x0401u, 0x0401u,
    0x0401u, 0x0401u, 0x0401u, 0x0401u, 0x0401u, 0x0401u, 0x0601u, 0x0602u, 0x0602u, 0x0402u, 0x0402u, 0x0402u,
    0x0402u, 0x0402u, 0x0402u, 0x0402u, 0x0402u, 0x0402u, 0x0402u, 0x0402u, 0x0402u, 0x0402u, 0x0602u, 0x0602u,
    0x0402u, 0x0402u, 0x0402u, 0x0402u, 0x0402u, 0x0402u, 0x0402u, 0x0402u, 0x0402u, 0x0402u, 0x0402u, 0x0402u,
    0x0402u, 0x0602u, 0x068Eu, 0x068Eu, 0x048Eu, 0x048Eu, 0x048Eu, 0x048Eu, 0x048Eu, 0x048Eu, 0x048Eu, 0x048Eu,
    0x048Eu, 0x048Eu, 0x048Eu, 0x048Eu, 0x048Eu, 0x068Eu, 0x068Eu, 0x048Eu, 0x048Eu, 0x048Eu, 0x048Eu, 0x048Eu,
    0x048Eu, 0x048Eu, 0x048Eu, 0x048Eu, 0x048Eu, 0x048Eu, 0x048Eu, 0x048Eu, 0x068Eu, 0x0667u, 0x0622u, 0x0622u,
    0x0667u, 0x06B3u, 0x06B3u, 0x06B3u, 0x0667u, 0x061Du, 0x061Du, 0x061Du, 0x061Eu, 0x0667u, 0x0603u, 0x0603u,
    0x0603u, 0x0603u, 0x0667u, 0x0609u, 0x0609u, 0x0609u, 0x0609u, 0x0667u, 0x0600u, 0x0600u, 0x0600u, 0x0667u,
    0x0687u, 0x0687u, 0x0687u, 0x0687u, 0x0667u, 0x063Au, 0x063Au, 0x0667u, 0x06ACu, 0x06ACu, 0x0667u, 0x06B4u,
    0x06B4u, 0x0667u, 0x066Eu, 0x066Eu, 0x0667u, 0x06A2u, 0x06A2u, 0x06A2u, 0x06A2u, 0x06A2u, 0x06A2u, 0x06A2u,
    0x06A2u, 0x06A2u, 0x0667u, 0x0699u, 0x0699u, 0x0698u, 0x0635u, 0x06A1u, 0x06A1u, 0x06A1u, 0x0690u, 0x0691u,
    0x0669u, 0x0667u, 0x0664u, 0x0664u, 0x0667u, 0x0610u, 0x0610u, 0x0667u, 0x0611u, 0x0611u, 0x0667u, 0x068Fu,
    0x068Fu, 0x068Fu, 0x0634u, 0x038Fu, 0x061Fu, 0x069Bu, 0x068Fu, 0x06B2u, 0x069Cu, 0x0669u, 0x067Bu, 0x0675u,
    0x067Eu, 0x0670u, 0x067Fu, 0x0671u, 0x0667u, 0x069Du, 0x069Du, 0x0632u, 0x0667u, 0x06A1u, 0x065Cu, 0x065Cu,
    0x065Bu, 0x0674u, 0x0674u, 0x066Du, 0x066Du, 0x0667u, 0x0661u, 0x0667u, 0x0660u, 0x06B5u, 0x0667u, 0x0677u,
    0x0677u, 0x0678u, 0x0679u, 0x0667u, 0x065Au, 0x0659u, 0x0656u, 0x0657u, 0x0658u, 0x0628u, 0x0688u, 0x0655u,
    0x06B5u, 0x06B5u, 0x0667u, 0x06A3u, 0x06A3u, 0x06A3u, 0x06A3u, 0x06A3u, 0x06A3u, 0x06B5u, 0x0667u, 0x064Cu,
    0x064Cu, 0x06B5u, 0x06B5u, 0x066Au, 0x0667u, 0x0673u, 0x06A4u, 0x0667u, 0x0673u, 0x06A5u, 0x0673u, 0x0667u,
    0x0620u, 0x0620u, 0x0667u, 0x0621u, 0x0621u, 0x06B5u, 0x06B5u, 0x06B5u, 0x06B5u, 0x06B5u, 0x06B5u, 0x06B5u,
    0x06B5u, 0x06B5u, 0x06B5u, 0x06B5u, 0x06B5u, 0x06B5u, 0x065Eu, 0x066Bu, 0x0667u, 0x066Fu, 0x060Du, 0x066Fu,
    0x064Bu, 0x0667u, 0x064Bu, 0x064Bu, 0x064Bu, 0x064Bu, 0x064Bu, 0x064Bu, 0x064Bu, 0x064Bu, 0x064Bu, 0x0667u,
    0x0614u, 0x061Au, 0x0615u, 0x0615u, 0x0616u, 0x0618u, 0x061Cu, 0x0617u, 0x060Fu, 0x0619u, 0x0368u, 0x0613u,
    0x0613u, 0x0667u, 0x064Eu, 0x064Eu, 0x064Du, 0x0608u, 0x0608u, 0x0612u, 0x0667u, 0x0696u, 0x0663u, 0x0663u,
    0x0667u, 0x062Cu, 0x062Eu, 0x0672u, 0x06AAu, 0x06A9u, 0x06A8u, 0x0676u, 0x064Fu, 0x060Au, 0x06ADu, 0x060Eu,
    0x06AEu, 0x06AFu, 0x0667u, 0x067Du, 0x067Cu, 0x0667u, 0x06A0u, 0x06A0u, 0x06A0u, 0x0667u, 0x0651u, 0x0651u,
    0x0651u, 0x0667u, 0x0695u, 0x0695u, 0x0695u, 0x0667u, 0x0666u, 0x0666u, 0x0667u, 0x0686u, 0x0686u, 0x0686u,
    0x0667u, 0x060Cu, 0x060Cu, 0x060Bu, 0x0624u, 0x0624u, 0x0624u, 0x0667u, 0x0653u, 0x0653u, 0x0652u, 0x0624u,
    0x0624u, 0x0624u, 0x067Au, 0x065Fu, 0x069Eu,
};
static const uint16_t k_sg698_meta_bits[] = {
    2357u, 2366u, 2370u, 2370u, 2370u, 2370u, 2370u, 2370u, 2370u, 2370u, 2370u, 2370u,
    2370u, 2370u, 2370u, 2356u, 2368u, 2372u, 2372u, 2372u, 2372u, 2372u, 2372u, 2372u,
    2372u, 2372u, 2372u, 2372u, 2372u, 2372u, 2356u, 2357u, 2367u, 2371u, 2371u, 2371u,
    2371u, 2371u, 2371u, 2371u, 2371u, 2371u, 2371u, 2371u, 2371u, 2371u, 2356u, 2369u,
    2373u, 2373u, 2373u, 2373u, 2373u, 2373u, 2373u, 2373u, 2373u, 2373u, 2373u, 2373u,
    2373u, 2356u, 2357u, 2367u, 2371u, 2371u, 2371u, 2371u, 2371u, 2371u, 2371u, 2371u,
    2371u, 2371u, 2371u, 2371u, 2371u, 2356u, 2369u, 2373u, 2373u, 2373u, 2373u, 2373u,
    2373u, 2373u, 2373u, 2373u, 2373u, 2373u, 2373u, 2373u, 2356u, 2229u, 2213u, 2228u,
    3125u, 3128u, 3073u, 3124u, 3125u, 3129u, 3075u, 3124u, 3075u, 3125u, 3130u, 3075u,
    3075u, 3124u, 3125u, 3130u, 3075u, 3075u, 3124u, 3125u, 3130u, 3075u, 3124u, 3125u,
    3131u, 3074u, 3074u, 3124u, 3125u, 3073u, 3124u, 3125u, 3074u, 3124u, 3125u, 3073u,
    3124u, 3125u, 3076u, 3124u, 3125u, 3132u, 3106u, 3106u, 3106u, 3106u, 3106u, 3106u,
    3106u, 3124u, 3125u, 3120u, 3124u, 3120u, 3126u, 3080u, 3080u, 3080u, 3123u, 3123u,
    3081u, 3125u, 3076u, 3124u, 3125u, 3106u, 3124u, 3125u, 3106u, 3124u, 2485u, 2462u,
    2459u, 2433u, 2456u, 2487u, 2460u, 2439u, 2455u, 2461u, 2439u, 2441u, 2450u, 2446u,
    2444u, 2465u, 2444u, 2463u, 2485u, 2451u, 2452u, 2453u, 2997u, 2952u, 3014u, 2945u,
    2945u, 2958u, 2958u, 2958u, 2958u, 2997u, 2957u, 2997u, 2957u, 3255u, 2997u, 3015u,
    2975u, 2975u, 2956u, 2997u, 3016u, 2944u, 2945u, 2945u, 2945u, 2944u, 2944u, 2944u,
    3255u, 3255u, 2997u, 3017u, 2944u, 2944u, 2944u, 2944u, 2944u, 3255u, 2997u, 3022u,
    3018u, 3255u, 3255u, 2954u, 2997u, 2977u, 3019u, 2997u, 2977u, 3019u, 2977u, 2997u,
    3023u, 3024u, 2997u, 3023u, 3024u, 3255u, 3255u, 3255u, 3255u, 3255u, 3255u, 3255u,
    3255u, 3255u, 3255u, 3255u, 3255u, 3255u, 2944u, 2955u, 2997u, 2976u, 3020u, 2976u,
    2999u, 2997u, 2999u, 2999u, 2999u, 2999u, 2999u, 2999u, 2999u, 2999u, 2999u, 2997u,
    3021u, 2945u, 2945u, 2945u, 2993u, 2994u, 2948u, 2999u, 2944u, 2951u, 2999u, 2743u,
    2749u, 2101u, 2084u, 2052u, 2049u, 2083u, 2083u, 2083u, 2101u, 2055u, 2743u, 2749u,
    2869u, 2831u, 2831u, 2832u, 2820u, 2820u, 2861u, 2820u, 2820u, 2816u, 2829u, 2820u,
    2820u, 2862u, 2869u, 2823u, 2863u, 2869u, 2855u, 2854u, 2816u, 2869u, 2855u, 2854u,
    2816u, 2869u, 2857u, 2856u, 2816u, 2869u, 2858u, 2816u, 2869u, 2855u, 2854u, 2816u,
    2869u, 2859u, 2860u, 2817u, 2892u, 2816u, 2816u, 2869u, 2859u, 2860u, 2817u, 2892u,
    2816u, 2816u, 2833u, 2833u, 2820u,
};
static const uint8_t k_sg698_meta_sub[] = {
    0x00, 0x08, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00,
    0x08, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00, 0x00,
    0x08, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00, 0x08,
    0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00, 0x00, 0x08,
    0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00, 0x08, 0x18,
    0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x10, 0x20, 0x00, 0x00, 0x00,
    0x10, 0x20, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x10, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66,
    0x77, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x60, 0x60, 0x60, 0x70, 0x60, 0x70, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00, 0x00, 0x10,
    0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x20, 0x30, 0x00,
    0x00, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x00, 0x00, 0x00, 0x00, 0x11, 0x22, 0x33, 0x44,
    0x55, 0x00, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x11, 0x00, 0x00, 0x11, 0x00, 0x00,
    0x00, 0x11, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x10, 0x20, 0x30, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10,
    0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00,
    0x00, 0x00, 0x10, 0x00, 0x00, 0x10, 0x20, 0x00, 0x00, 0x10, 0x00, 0x00, 0x10, 0x20, 0x00, 0x10,
    0x00,
};

_Static_assert(sizeof(k_sg698_get_keys) / sizeof(k_sg698_get_keys[0])
                   == sizeof(k_sg698_meta_arg) / sizeof(k_sg698_meta_arg[0]),
               "key/meta length mismatch");
_Static_assert(sizeof(k_sg698_get_keys) / sizeof(k_sg698_get_keys[0])
                   == sizeof(k_sg698_meta_bits) / sizeof(k_sg698_meta_bits[0]),
               "meta bits length mismatch");
_Static_assert(sizeof(k_sg698_get_keys) / sizeof(k_sg698_get_keys[0])
                   == sizeof(k_sg698_meta_sub) / sizeof(k_sg698_meta_sub[0]),
               "meta sub length mismatch");

/* index policy: 1 = any index, 2 = open (index > row), 0 = DAR */
static const uint32_t k_sg698_group_keys[] = {
    0x000001u, 0x000002u, 0x000003u, 0x000004u, 0x000005u, 0x001001u, 0x001002u, 0x001003u, 0x001004u, 0x001005u, 0x002001u, 0x002002u,
    0x002003u, 0x002004u, 0x002005u, 0x110001u, 0x110002u, 0x110003u, 0x200001u, 0x200002u, 0x200003u, 0x200101u, 0x200102u, 0x200103u,
    0x200104u, 0x200401u, 0x200402u, 0x200403u, 0x200601u, 0x200602u, 0x200603u, 0x200701u, 0x200702u, 0x200703u, 0x200A01u, 0x200A02u,
    0x200A03u, 0x200F01u, 0x200F02u, 0x200F03u, 0x201001u, 0x201002u, 0x201003u, 0x201101u, 0x201102u, 0x201103u, 0x201301u, 0x201302u,
    0x201303u, 0x201401u, 0x201402u, 0x201403u, 0x201501u, 0x201502u, 0x201503u, 0x201504u, 0x201505u, 0x201E02u, 0x202002u, 0x202102u,
    0x202202u, 0x202302u, 0x202402u, 0x203101u, 0x203102u, 0x203103u, 0x204001u, 0x204002u, 0x204003u, 0x204101u, 0x204102u, 0x204103u,
    0x300501u, 0x300502u, 0x300503u, 0x300504u, 0x300505u, 0x300507u, 0x30050Au, 0x30050Bu, 0x30050Cu, 0x30050Eu, 0x30050Fu, 0x330002u,
    0x330202u, 0x330C02u, 0x331402u, 0x331502u, 0x332001u, 0x332002u, 0x332003u, 0x400001u, 0x400002u, 0x400005u, 0x400022u, 0x400042u,
    0x400062u, 0x400082u, 0x400101u, 0x400102u, 0x400201u, 0x400202u, 0x400302u, 0x400401u, 0x400402u, 0x400701u, 0x400702u, 0x400802u,
    0x400902u, 0x400C01u, 0x400C02u, 0x401002u, 0x401101u, 0x401102u, 0x401202u, 0x401302u, 0x401322u, 0x401401u, 0x401402u, 0x401501u,
    0x401502u, 0x401522u, 0x401601u, 0x401602u, 0x401701u, 0x401702u, 0x401C02u, 0x401D02u, 0x410202u, 0x410302u, 0x410402u, 0x410502u,
    0x410602u, 0x410603u, 0x410604u, 0x410702u, 0x410902u, 0x410B02u, 0x411102u, 0x411202u, 0x411222u, 0x411601u, 0x411602u, 0x411622u,
    0x430000u, 0x430001u, 0x430002u, 0x430003u, 0x430004u, 0x430005u, 0x430006u, 0x430007u, 0x430008u, 0x430009u, 0x43000Au, 0x440001u,
    0x440003u, 0x440004u, 0x440005u, 0x440102u, 0x600000u, 0x600002u, 0x800001u, 0x800002u, 0x800004u, 0x800005u, 0x800101u, 0x800102u,
    0xE00000u, 0xE00002u, 0xF10001u, 0xF10002u, 0xF10003u, 0xF10004u, 0xF10005u, 0xF10006u, 0xF10007u, 0xF1000Eu, 0xF1000Fu, 0xF10011u,
    0xF10012u, 0xF10013u, 0xF10014u, 0xF10015u, 0xF10101u, 0xF10102u, 0xF10103u, 0xF20101u, 0xF20102u, 0xF20103u, 0xF20201u, 0xF20202u,
    0xF20203u, 0xF20501u, 0xF20502u, 0xF20503u, 0xF20701u, 0xF20702u, 0xF20703u, 0xF20901u, 0xF20902u, 0xF20903u, 0xF30001u, 0xF30002u,
    0xF30003u, 0xF30004u, 0xF30101u, 0xF30102u, 0xF30103u, 0xF30104u, 0xFFFE00u, 0xFFFF02u,
};
static const uint16_t k_sg698_group_bits[] = {
    11264u, 2048u, 11279u, 2048u, 11294u, 11295u, 2048u, 11310u, 2048u, 11325u, 11326u, 2048u,
    11341u, 2048u, 11356u, 11357u, 11358u, 11359u, 11360u, 3072u, 11363u, 11364u, 3072u, 11367u,
    11368u, 11369u, 3072u, 11373u, 11374u, 3072u, 11378u, 11379u, 3072u, 11382u, 11383u, 3072u,
    11387u, 11388u, 11389u, 11390u, 11391u, 11392u, 11393u, 11394u, 11395u, 11396u, 11397u, 11398u,
    11399u, 11400u, 3072u, 11409u, 11410u, 11411u, 11412u, 11413u, 11414u, 11415u, 11416u, 11417u,
    11418u, 11419u, 11420u, 11421u, 11422u, 11423u, 11424u, 11425u, 11426u, 11427u, 11428u, 11429u,
    11430u, 11431u, 11432u, 11433u, 11434u, 9899u, 11436u, 11437u, 11438u, 11439u, 11440u, 11441u,
    11442u, 11443u, 3072u, 3072u, 11448u, 19642u, 11451u, 11452u, 11453u, 3072u, 11457u, 11458u,
    11459u, 11460u, 11461u, 11462u, 11463u, 11464u, 11465u, 11466u, 3072u, 11471u, 3072u, 11480u,
    11481u, 11482u, 3072u, 11489u, 11490u, 19684u, 11493u, 11494u, 11495u, 11496u, 19690u, 11499u,
    19693u, 11502u, 11503u, 19697u, 11506u, 19700u, 11509u, 11510u, 11511u, 11512u, 11513u, 11514u,
    11515u, 11516u, 11517u, 11518u, 11519u, 11520u, 11521u, 11522u, 11523u, 11524u, 3072u, 11527u,
    11528u, 11529u, 11530u, 11531u, 11532u, 11533u, 11534u, 11535u, 11536u, 11537u, 11538u, 11539u,
    3072u, 11548u, 11549u, 10014u, 11551u, 11552u, 11553u, 19749u, 11558u, 11559u, 11560u, 11561u,
    11562u, 11563u, 11564u, 11565u, 11566u, 11567u, 11568u, 11569u, 11570u, 11571u, 11572u, 11573u,
    11574u, 11575u, 11576u, 11577u, 11578u, 11579u, 11580u, 11581u, 3072u, 11584u, 11585u, 3072u,
    11588u, 11589u, 3072u, 11592u, 11593u, 11594u, 11595u, 11596u, 3072u, 11599u, 11600u, 19794u,
    11603u, 3072u, 11607u, 19801u, 11610u, 3072u, 3072u, 11616u,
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

static int sg698_group(const uint32_t *keys, uint16_t count, uint32_t key)
{
    return sg698_bsearch(keys, count, key);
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
    const uint16_t *meta_arg;
    const uint16_t *meta_bits;
    const uint8_t *meta_sub;
    const uint32_t *group_keys;
    const uint16_t *group_bits;
    const uint8_t *dar;
    const uint8_t *mask;
    uint16_t count;
    uint16_t group_count;
} nd_sg698_table_t;

static const nd_sg698_table_t k_sg698_tables[3] = {
    { k_sg698_get_keys, k_sg698_meta_arg, k_sg698_meta_bits, k_sg698_meta_sub,
      k_sg698_group_keys, k_sg698_group_bits, k_sg698_get_dar, k_sg698_get_mask, 353u, 212u },
    { NULL, NULL, NULL, NULL, NULL, NULL, k_sg698_set_dar, k_sg698_set_mask, 0u, 0u },
    { NULL, NULL, NULL, NULL, NULL, NULL, k_sg698_action_dar, k_sg698_action_mask, 0u, 0u },
};

static void sg698_meta_at(const nd_sg698_table_t *table, uint16_t index,
                          nd_obj_meta_t *meta)
{
    uint16_t bits = table->meta_bits[index];
    meta->arg_or_fn = table->meta_arg[index];
    meta->wire_type = (uint8_t)(bits & 0x7Fu);
    meta->kind = (uint8_t)((bits >> 7) & 0x0Fu);
    meta->perm_sec = (uint8_t)((bits >> 11) & 0x07u);
    meta->sub_id = table->meta_sub[index];
}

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
        nd_obj_meta_t meta;
        sg698_meta_at(table, (uint16_t)hit, &meta);
        return sg698_call(ctx, &meta, attr, req, rsp);
    }
    hit = sg698_group(table->group_keys, table->group_count,
                      ((uint32_t)req->oid << 8) | attr);
    if (hit >= 0) {
        uint16_t group = table->group_bits[hit];
        uint8_t dar = (uint8_t)((group >> 9) & 0x0Fu);
        uint8_t flags = (uint8_t)((group >> 13) & 0x03u);
        if (flags == 0) {
            return -(int)dar;
        }
        nd_obj_meta_t meta;
        sg698_meta_at(table, (uint16_t)(group & 0x1FFu), &meta);
        return sg698_call(ctx, &meta, attr, req, rsp);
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
