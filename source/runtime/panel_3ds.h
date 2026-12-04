#ifndef DRUSH_PANEL_3DS_H
#define DRUSH_PANEL_3DS_H

#include <citro2d.h>

bool runtime_panel_init(void);
void runtime_panel_exit(void);
enum { PANEL_TOUCH_VOLUME = -1 };
int runtime_panel_hit(int x, int y);
void runtime_panel_labels(const char *left, const char *right);
bool runtime_panel_dirty(void);
// Optional HUD images, top strip first and bottom strip second.
void runtime_panel_draw(const char *mode, unsigned volume, u32 touch_button,
                        const C2D_Image *hud, bool dialogue);

#endif
