/* JAC - application-page themes, independent of the client protocol.
 * SPDX-License-Identifier: MIT */
#ifndef JAC_APPLICATION_THEME_H
#define JAC_APPLICATION_THEME_H
#include <string.h>
typedef enum { JAC_THEME_NORMAL, JAC_THEME_DARK, JAC_THEME_CONTRAST,
               JAC_THEME_COUNT } JacTheme;
static inline const char *jac_theme_name(JacTheme theme)
{
    switch (theme) {
    case JAC_THEME_DARK: return "Dark";
    case JAC_THEME_CONTRAST: return "High Contrast";
    default: return "Normal";
    }
}
static inline JacTheme jac_theme_parse(const char *name)
{
    if (name) for (int i=0;i<JAC_THEME_COUNT;++i)
        if (!strcmp(name,jac_theme_name((JacTheme)i))) return (JacTheme)i;
    return JAC_THEME_NORMAL;
}
static inline const char *jac_theme_class(JacTheme theme)
{
    switch (theme) {
    case JAC_THEME_DARK: return "jac-app-dark";
    case JAC_THEME_CONTRAST: return "jac-app-contrast";
    default: return NULL;
    }
}
/* Only descendants of the selected application's scrolled window are
 * affected. Client SETSTYLE providers have higher priority. */
#define JAC_THEME_CSS(p,bg,fg,button,buttonfg,hover,active,border,accent,accentfg) \
    "." p ", ." p " viewport { background-color: " bg "; color: " fg "; } " \
    "." p " label { color: " fg "; } " \
    "." p " button, ." p " dropdown > button { background-image: none; background-color: " button "; color: " buttonfg "; border-color: " border "; } " \
    "." p " button label { color: " buttonfg "; } " \
    "." p " button:hover:not(:disabled) { background-color: " hover "; } " \
    "." p " button:active:not(:disabled) { background-color: " active "; } " \
    "." p " button:disabled { opacity: 0.55; } " \
    "." p " entry, ." p " textview, ." p " textview text, ." p " listview, ." p " popover contents { background-image: none; background-color: " bg "; color: " fg "; border-color: " border "; } " \
    "." p " entry selection, ." p " row:selected { background-color: " accent "; color: " accentfg "; } " \
    "." p " row:selected label { color: " accentfg "; } " \
    "." p " checkbutton check, ." p " checkbutton radio, ." p " switch, ." p " scale trough { background-image: none; background-color: " button "; border-color: " border "; color: " fg "; } " \
    "." p " checkbutton check:checked, ." p " checkbutton radio:checked, ." p " switch:checked, ." p " scale highlight { background-image: none; background-color: " accent "; color: " accentfg "; } " \
    "." p " scale slider, ." p " switch slider { background-image: none; background-color: " buttonfg "; border-color: " border "; } " \
    "." p " switch:checked slider { background-color: " accentfg "; } " \
    "." p " :focus-visible { outline-style: solid; outline-color: " accent "; } " \
    "." p " .jac-divider { background-color: " border "; } "
/* Momentary ADDBUTTON widgets carry this class in every theme. The
 * GTK content minimum plus vertical padding yields a roughly 40 px
 * button, while larger client-selected text can grow naturally. */
#define JAC_APP_BUTTON_CLASS "jac-app-button"
#define JAC_APP_BUTTON_GAP 1
static inline const char *jac_theme_css(void)
{
    return
    ".jac-app-button { min-height: 26px; padding-top: 6px; padding-bottom: 6px; "
    "border-radius: 5px; font-weight: 600; } "
    ".jac-app-button label { font-weight: 600; } "
    JAC_THEME_CSS("jac-app-dark","#202124","#F2F2F2","#404248","#FFFFFF","#50535A","#303238","#797D85","#9CC5FF","#101114")
    JAC_THEME_CSS("jac-app-contrast","#000000","#FFFFFF","#FFFFFF","#000000","#FFFF66","#D6D600","#FFFFFF","#FFFF66","#000000");
}
#undef JAC_THEME_CSS
#endif
