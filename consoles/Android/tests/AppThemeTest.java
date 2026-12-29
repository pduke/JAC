/* Application theme preference and client-color precedence. */
package org.jac.console.application;
import java.util.Arrays;
public class AppThemeTest {
    static void check(boolean v) { if (!v) throw new AssertionError(); }
    public static void main(String[] args) {
        check(Arrays.equals(AppTheme.labels(),new String[]{"Normal","Dark","High Contrast"}));
        check(AppTheme.parse("Blue")==AppTheme.NORMAL);
        check(AppTheme.parse(null)==AppTheme.NORMAL && AppTheme.parse("invalid")==AppTheme.NORMAL);
        for (AppTheme t:AppTheme.values()) {
            check(AppTheme.parse(t.label)==t);
            check(AppTheme.color("DEFAULT",t.foreground)==t.foreground);
            check(AppTheme.color("DEFAULT",t.button)==t.button);
            check(AppTheme.color("2459A6",t.button)==0xff2459a6);
            check(AppTheme.color("FFFFFF",t.buttonText)==0xffffffff);
            check(AppTheme.color("000000",t.border)==0xff000000);
        }
        System.out.println("Android themes, saved names, DEFAULT and explicit colors passed");
    }
}
