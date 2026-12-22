#ifndef NCO_MENU_H
#define NCO_MENU_H

/*
 * Menus: main menu (Single Player, Split Screen, NetCart), the NetCart
 * host/join screens and lobby, and battle setup.
 */
enum { M_MAIN, M_SINGLE, M_SPLIT, M_NC, M_NC_SCAN, M_NC_LOBBY, M_NC_SETUP,
       M_CAPTAINS, M_CAPT_ACT, M_NAME, M_RECORDS, M_PAK_LIST, M_YARD, M_YARD_SHIP,
       M_CAMP, M_CAMP_BRIEF, M_YARD_BUY, M_DASH };
extern int menu;
extern int pending_cmd;                 /* a NetCart command in flight */

void menu_update(void);

#endif
