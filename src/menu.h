#ifndef NCO_MENU_H
#define NCO_MENU_H

/*
 * Menus: main menu (Single Player, Split Screen, NetCart), the NetCart
 * host/join screens and lobby, and battle setup.
 */
enum { M_MAIN, M_SINGLE, M_SPLIT, M_NC, M_NC_SCAN, M_NC_LOBBY, M_NC_SETUP };
extern int menu;
extern int pending_cmd;                 /* a NetCart command in flight */

void menu_update(void);

#endif
