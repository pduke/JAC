/* JAC - application-page themes, independent of the wire protocol.
 * SPDX-License-Identifier: MIT */
package org.jac.console.application;

public enum AppTheme {
    NORMAL("Normal",0xfff5f5f5,0xff000000,0xffe0e0e0,0xff000000,0xff888888,0xff404040,0xfff5f5f5),
    DARK("Dark",0xff202124,0xfff2f2f2,0xff404248,0xffffffff,0xff797d85,0xff9cc5ff,0xff101114),
    HIGH_CONTRAST("High Contrast",0xff000000,0xffffffff,0xffffffff,0xff000000,0xffffffff,0xffffff66,0xff000000);

    public final String label;
    final int background, foreground, button, buttonText, border, accent, accentText;
    AppTheme(String label,int background,int foreground,int button,int buttonText,int border,int accent,int accentText) {
        this.label=label; this.background=background; this.foreground=foreground;
        this.button=button; this.buttonText=buttonText; this.border=border; this.accent=accent; this.accentText=accentText;
    }
    public static AppTheme parse(String label) {
        for (AppTheme theme:values()) if (theme.label.equals(label)) return theme;
        return NORMAL;
    }
    public static String[] labels() {
        AppTheme[] themes=values();
        String[] labels=new String[themes.length];
        for (int i=0;i<themes.length;i++) labels[i]=themes[i].label;
        return labels;
    }
    // DEFAULT is interpreted per property. An explicit client color wins.
    static int color(String value,int fallback) {
        return "DEFAULT".equals(value)?fallback:0xff000000|Integer.parseInt(value,16);
    }
}
