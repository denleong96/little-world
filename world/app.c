/* SPDX-License-Identifier: MPL-2.0 */
/* Little World: the app itself is world.c, compiled for speed; here is only its way to the screen. */
void scr_send(const uint16_t *px);
void scr_sync(void);
void scr_sync(void) { lcd_sync(); }
void scr_send(const uint16_t *px) { lcd_blit(0, 0, 240, 240, px); }
