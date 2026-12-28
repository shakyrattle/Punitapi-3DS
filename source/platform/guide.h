// The guide's text, for menu.c. Up to five lines of about 34 letters per page.
// Facts come from English and Japanese player guides (docs/CREDITS.md) and from the program; what was not checked is marked as hearsay.
typedef struct { const char *head, *line[5]; } GuidePage;
typedef struct { const char *name; int icon; GuidePage page[3]; } GuideTopic;
static const GuideTopic guide[8]={
{"First steps",G_STAR,{
 {"Welcome!",{"Tapi-chan are little pearls that","hide in your drink. Catch them,","turn them into new drinks, and","grow your stall into a castle!"}},
 {"What to do",{"1. Catch Tapi-chan.","2. Work to earn coins.","3. Buy ingredients in the shop.","4. Mix new drinks.","5. Watch your stall grow!"}}}},
{"Controls",G_PAD,{
 {"In menus",{"D-pad or Circle Pad: move","A: OK        B: back","Or touch the toy's buttons: Select","goes to the next choice."}},
 {"The straw",{"Left and right, or L and R: stir","X or Y: push the straw down","On the touch screen, slide to stir.","Tap to push, hold to keep pushing."}},
 {"The console",{"START or Menu: pause","? button: this guide","SELECT: size of the picture"}}}},
{"Your stall",G_HOUSE,{
 {"Home",{"Your pearls float in the drink.","If they look sad, stir to cheer","them up. Press A for the menu."}},
 {"Top row",{"Magnifier: catch Tapi-chan","Pearl: change your drink and which","pearls swim in it","Bear girl: work"}},
 {"Bottom row",{"Cart: shop","Blender: make drinks","Book: all you have found","Gear: birthday and reset"}}}},
{"Catching",G_FIND,{
 {"Prepare a drink",{"Choose a drink, ice and sugar,","then press A. Which pearls come","is mostly luck, so try often!"}},
 {"Stir and push",{"Swing the straw to stir. One pearl","will be marked. When it floats into","the big heart and the heart gets","darker, push the straw down."}},
 {"Suck it up",{"Hold the straw down to pull the","pearl up, but let go before the","meter turns red. If arrows show","up, swing to shake off the others."}}}},
{"Work",G_COIN,{
 {"Earn coins",{"Six little games pay you in coins.","Two are open at first. The others","open as you play."}},
 {"Games 1 to 3",{"1. Catch the pearls, avoid the","    bad ones.","2. Push straws into the cups, but","    never into a can.","3. Match each guest's lid and cup."}},
 {"Games 4 to 6",{"4. Copy the dance moves.","5. Swing the straw to clean the","    floor.","6. Find the pairs of cards."}}}},
{"Shop",G_CART,{
 {"Ingredients",{"Spend your coins on ingredients.","Choose one, then how many. You","will need them for the blender."}}}},
{"Drinks",G_MIX,{
 {"The blender",{"Choose a Tapi-chan. Its bubble","shows an ingredient it would like.","Pick your ingredients, choose OK,","then swing the straw to mix."}},
 {"A bigger stall",{"New drinks go on your menu. There","are five ranks: complete one and","your stall grows. Early drinks need","one ingredient, later ones more."}}}},
{"Rare pearls",G_CLOCK,{
 {"On the hour",{"Rare pearls come when the clock","shows :00. Have your drink ready","and start stirring in that minute.","The clock is your console's clock."}},
 {"Who comes when",{"Moon: at 18:00, 19:00 and 20:00","Most months also have their own","visitor at every other hour, like","Santa in December."}},
 {"Players also say",{"Birthday comes on your birthday.","Rainbow comes early in the day,","Devil late in the evening, Pearl","once you have found 99 others."}}}},
};
