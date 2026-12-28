// The guide, for menu.c: up to five lines of about 34 letters per page, then pictures and short texts at a place of their own.
// With three lines or fewer the text moves up, for a row of pictures below it.
// Facts come from English and Japanese player guides (docs/CREDITS.md) and from the program (docs/SECRETS.md).
#define GUIDE_PAGES 5
#define ART 1000 // pictures from here on are the game's sprites (gpl.h), the others are ours (ui.h)
#define DARK_ART 2000 // the same as silhouettes, for pearls the player should discover
typedef struct { short x,y; const char *text; int pic; } Spot; // a text (centred if pic is 1) on this baseline, or a picture around this point
typedef struct { const char *head, *line[5]; Spot spot[13]; } GuidePage;
typedef struct { const char *name; int icon; GuidePage page[GUIDE_PAGES]; } GuideTopic;
#define P(x,y,p) {x,y,0,ART+ART_##p}
#define S(x,y,p) {x,y,0,DARK_ART+ART_##p}
#define T(x,y,t) {x,y,t,0}
#define C(x,y,t) {x,y,t,1}
static const GuideTopic guide[8]={
{"First steps",ART+ART_TAPI,{
 {"Welcome!",{"Tapi-chan are little pearls that","hide in your drink. Catch them, mix","new drinks and grow your stall!"},
  {P(46,172,TAPI),P(100,172,RABBIT),P(160,172,D_RABBIT),P(218,172,PANDA),P(274,172,D_PANDA)}},
 {"What to do",{0},{P(36,112,FIND),T(60,118,"1. Catch"),P(180,112,BEAR),T(204,118,"2. Work"),P(36,150,CART),T(60,156,"3. Shop"),P(180,150,MIX),T(204,156,"4. Mix"),
  C(160,188,"5. Watch your stall grow!")}}}},
{"Controls",G_PAD,{
 {"In menus",{"D-pad or Circle Pad: move","A: OK        B: back","Or touch the toy's buttons: Select","goes to the next choice."}},
 {"The straw",{"Left and right, or L and R: stir","X or Y: push the straw down","On the touch screen, slide to stir.","Tap to push, hold to keep pushing."}},
 {"The console",{"START or Menu: pause","? button: this guide","SELECT: size of the picture"}}}},
{"Your stall",ART+ART_BOOTH,{
 {"Home",{"Your pearls float in the drink.","If they look sad, stir to cheer","them up. Press A for the menu."},{P(110,172,SAD),{160,172,0,I_NEXT},P(210,172,HAPPY)}},
 {"Top row",{0},{P(38,110,FIND),T(64,116,"Catch Tapi-chan"),P(38,145,SWAP),T(64,142,"Change your drink and"),T(64,161,"the pearls that swim in it"),P(38,180,BEAR),T(64,186,"Work to earn coins")}},
 {"Bottom row",{0},{P(38,118,CART),T(64,124,"Shop"),P(174,118,MIX),T(200,124,"Mix drinks"),P(38,168,BOOK),T(64,165,"All you"),T(64,184,"have found"),P(174,168,GEAR),T(200,165,"Birthday"),T(200,184,"and reset")}}}},
{"Catching",ART+ART_FIND,{
 {"Prepare a drink",{"Choose a drink, ice and sugar,","then press A. Which pearls come","is mostly luck, so try often!"},
  {P(44,172,D_BIRD),P(102,172,D_MELON),P(160,172,D_PINE),P(218,172,D_BERRY),P(274,172,D_PANDA)}},
 {"Stir and push",{"Swing the straw to stir. One pearl","will be marked. When it floats into","the big heart and the heart gets","darker, push the straw down."},{P(246,74,CAT),P(286,74,BERRY)}},
 {"Suck it up",{"Hold the straw down to pull the","pearl up, but let go before the","meter turns red. If arrows show","up, swing to shake off the others."},{P(246,74,SHOCK),P(286,74,RABBIT)}}}},
{"Work",ART+ART_BEAR,{
 {"Earn coins",{"Six little games pay you in coins.","Two are open at first. The others","open as you play."},{P(160,172,GIRL)}},
 {"Games 1 to 3",{0},{P(58,120,CARD),P(160,120,CARD+1),P(262,120,CARD+2),C(58,164,"Catch good"),C(58,183,"pearls only"),C(160,164,"Pierce cups,"),C(160,183,"not cans"),C(262,164,"Match lids"),C(262,183,"and cups")}},
 {"Games 4 to 6",{0},{P(58,120,CARD+3),P(160,120,CARD+4),P(262,120,CARD+5),C(58,164,"Copy the"),C(58,183,"dance"),C(160,164,"Swing to"),C(160,183,"clean up"),C(262,164,"Find the"),C(262,183,"pairs")}}}},
{"Shop",ART+ART_CART,{
 {"Ingredients",{"Spend your coins on ingredients.","Choose one, then how many. You","will need them for the blender."},
  {P(44,172,MILK),P(102,172,CANDY),P(160,172,COOKIE),P(218,172,CHOCO),P(274,172,HONEY)}}}},
{"Drinks",ART+ART_MIX,{
 {"The blender",{"Choose a Tapi-chan. Its bubble","shows what it would like. Add it,","choose OK and swing the straw."},
  {P(76,172,PANDA),C(118,180,"+"),P(160,172,MATCHA),C(202,180,"="),P(244,172,D_PANDA)}}, // a recipe from the game's own table
 {"A bigger stall",{"New drinks go on your menu. There","are five ranks: complete one and","your stall grows."},{P(76,172,D_BIRD),P(160,172,STALL),P(244,172,D_PINE)}}}},
{"Rare pearls",ART+ART_STAR,{
 {"On the hour",{"Rare pearls come when the clock","shows :00. Set up your drink and","press A within that minute. Each","one stops by until you catch it."}},
 {"Early and late",{0},{S(44,117,RAINBOW),T(82,115,"6:00, 7:00 and 8:00,"),T(82,134,"from rank 2"),S(44,170,MOON),T(82,167,"18:00, 19:00 and 20:00,"),T(82,186,"from rank 2")}},
 {"Special days",{0},{S(44,117,SANTA),T(82,115,"Any hour in December. Each"),T(82,134,"other month has its own."),S(44,170,BIRTHDAY),T(82,176,"All day on your birthday")}},
 {"The hardest two",{0},{S(44,117,DEVIL),T(82,115,"18:00 to 20:00, rank 4,"),T(82,134,"after the evening pearl"),S(44,170,PEARL),T(82,167,"Any hour, once you have"),T(82,186,"caught 99 others")}},
 {"Secret signs",{"Four pearls answer to a secret","sign. While the straw waits, tap","Select and OK, eight taps in the","right order. Can you find one?"}}}},
};
#undef P
#undef S
#undef T
#undef C
