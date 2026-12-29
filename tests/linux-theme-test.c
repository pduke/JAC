/* Application theme preference and scoped CSS regression, no GTK required. */
#include <assert.h>
#include <stdio.h>
#include "../consoles/Linux/application-theme.h"
int main(void)
{
    const char *names[]={"Normal","Dark","High Contrast"};
    assert(jac_theme_parse(NULL)==JAC_THEME_NORMAL);
    assert(jac_theme_parse("not a theme")==JAC_THEME_NORMAL);
    assert(jac_theme_parse("Blue")==JAC_THEME_NORMAL);
    assert(JAC_THEME_COUNT==3);
    assert(jac_theme_class(JAC_THEME_NORMAL)==NULL);
    const char *css=jac_theme_css();
    assert(!strstr(css,"jac-app-blue"));
    assert(!strcmp(JAC_APP_BUTTON_CLASS,"jac-app-button"));
    assert(JAC_APP_BUTTON_GAP==1);
    assert(strstr(css,".jac-app-button { min-height: 26px; padding-top: 6px; padding-bottom: 6px;"));
    assert(strstr(css,".jac-app-button label { font-weight: 600; }"));
    for (int i=0;i<JAC_THEME_COUNT;++i) {
        assert(!strcmp(jac_theme_name((JacTheme)i),names[i]));
        assert(jac_theme_parse(names[i])==(JacTheme)i);
        if (i) {
            const char *scope=jac_theme_class((JacTheme)i);
            assert(scope && strstr(css,scope));
        }
    }
    /* Every CSS selector starts with a named application scope, never
       a global widget selector. Commas separate selectors, not values. */
    const char *p=css;
    while (*p) {
        while (*p==' ') ++p;
        if (!*p) break;
        assert(!strncmp(p,".jac-app-",9));
        const char *end=strchr(p,'{'); assert(end);
        for (const char *comma=strchr(p,',');comma && comma<end;comma=strchr(comma+1,',')) {
            const char *q=comma+1; while (*q==' ') ++q;
            assert(!strncmp(q,".jac-app-",9));
        }
        p=strchr(end,'}'); assert(p); ++p;
    }
    puts("Linux application theme names, unknown fallback and scoped CSS passed");
}
