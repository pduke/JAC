/* JAC - JSON Automation Console | Paul Duke | MIT | 2026-12-17 */
package org.jac.console.application;
import org.jac.console.protocol.Protocol;
import java.util.Arrays;
import java.util.Map;

public final class ScreenTest {
    private static int checks;
    private static void eq(Object expected,Object actual) {
        ++checks;
        if (!expected.equals(actual)) throw new AssertionError("Expected "+expected+" got "+actual);
    }
    private static Map<String,String> apply(ScreenModel screen,String json) throws Exception {
        return screen.apply(Protocol.parseRequest(json));
    }
    private static void bad(ScreenModel screen,String json,String prefix) throws Exception {
        long before=screen.snapshotAfter(-1).revision;
        try { apply(screen,json); throw new AssertionError("Accepted "+json); }
        catch (Protocol.ProtocolException err) {
            eq(true,err.getMessage().startsWith(prefix));
            eq(before,screen.snapshotAfter(-1).revision);
        }
    }
    public static void main(String[] args) throws Exception {
        ScreenModel model=new ScreenModel();
        model.dimensions(360,640);
        Map<String,String> console=apply(model,"{\"REQ\":\"GETCONSOLE\"}");
        eq("ANDROID",console.get("PLATFORM")); eq("360",console.get("WIDTH")); eq("640",console.get("HEIGHT"));
        apply(model,"{\"REQ\":\"SETTITLE\",\"TITLE\":\"Calculator\"}");
        apply(model,"{\"REQ\":\"BLANK\"}");
        eq("Calculator",model.snapshotAfter(-1).title);
        apply(model,"{\"REQ\":\"ADDTEXT\",\"ID\":\"1\",\"TEXT\":\"0\",\"WEIGHT\":\"1\",\"VALIGN\":\"FILL\",\"GRAVITY\":\"RIGHT\",\"FGCOLOR\":\"A6F5B2\"}");
        apply(model,"{\"REQ\":\"NEWLINE\",\"WEIGHT\":\"1\"}");
        apply(model,"{\"REQ\":\"ADDSPACE\",\"HEIGHT\":\"2\"}");
        apply(model,"{\"REQ\":\"ADDBUTTON\",\"ID\":\"101\",\"TEXT\":\"DEG\",\"WEIGHT\":\"1\",\"SIZE\":\"LARGE\"}");
        apply(model,"{\"REQ\":\"ADDSPACE\",\"WEIGHT\":\"1\"}");
        apply(model,"{\"REQ\":\"ADDBUTTON\",\"ID\":\"102\",\"TEXT\":\"π\",\"WEIGHT\":\"1\"}");
        apply(model,"{\"REQ\":\"NEWLINE\"}");
        apply(model,"{\"REQ\":\"ADDLINE\",\"HEIGHT\":\"SMALL\"}");
        ScreenModel.Snapshot display=model.snapshotAfter(-1);
        eq(1.0,display.rows.get(0).weight);
        eq(ScreenModel.Kind.VSPACE,display.rows.get(1).items.get(0).kind);
        ScreenModel.Item button=display.rows.get(2).items.get(0);
        eq(true,model.activeButton("101",button.token));
        eq(ScreenModel.Kind.HSPACE,display.rows.get(2).items.get(1).kind);
        eq(ScreenModel.Kind.LINE,display.rows.get(3).items.get(0).kind);
        eq("DEG",apply(model,"{\"REQ\":\"GETBUTTON\",\"ID\":\"101\"}").get("TEXT"));
        apply(model,"{\"REQ\":\"SETBUTTON\",\"ID\":\"101\",\"TEXT\":\"RAD\"}");
        apply(model,"{\"REQ\":\"SETTEXT\",\"ID\":\"1\",\"TEXT\":\"3.14159\"}");
        apply(model,"{\"REQ\":\"SETSTYLE\",\"ID\":\"101\",\"BGCOLOR\":\"123abc\",\"BORDERCOLOR\":\"FFFFFF\"}");
        apply(model,"{\"REQ\":\"SETSTYLE\",\"ID\":\"101\",\"BORDERCOLOR\":\"DEFAULT\"}");
        ScreenModel.Snapshot updated=model.snapshotAfter(display.revision);
        eq(display.structure,updated.structure);
        eq("3.14159",updated.rows.get(0).items.get(0).text);
        eq("A6F5B2",updated.rows.get(0).items.get(0).fg);
        eq("0",display.rows.get(0).items.get(0).text);
        eq("RAD",updated.rows.get(2).items.get(0).text);
        eq("123abc",updated.rows.get(2).items.get(0).bg);
        eq("DEFAULT",updated.rows.get(2).items.get(0).border);
        bad(model,"{\"REQ\":\"ADDBUTTON\",\"ID\":\"101\"}","DUPLICATEID");
        bad(model,"{\"REQ\":\"ADDTEXT\",\"ID\":\"0\"}","INVALIDPARAM");
        bad(model,"{\"REQ\":\"ADDBUTTON\"}","MISSINGPARAM");
        bad(model,"{\"REQ\":\"SETTEXT\",\"ID\":\"101\",\"TEXT\":\"x\"}","INVALIDCONTROL");
        bad(model,"{\"REQ\":\"SETTEXT\",\"ID\":\"9\",\"TEXT\":\"x\"}","UNKNOWNID");
        bad(model,"{\"REQ\":\"ADDTEXT\",\"WEIGHT\":\"-1\"}","INVALIDPARAM");
        bad(model,"{\"REQ\":\"ADDTEXT\",\"WEIGHT\":\"Infinity\"}","INVALIDPARAM");
        bad(model,"{\"REQ\":\"ADDTEXT\",\"SIZE\":\"BIG\"}","INVALIDPARAM");
        bad(model,"{\"REQ\":\"ADDTEXT\",\"VALIGN\":\"LEFT\"}","INVALIDPARAM");
        bad(model,"{\"REQ\":\"ADDSPACE\",\"HEIGHT\":\"2\",\"WEIGHT\":\"1\"}","INVALIDPARAM");
        bad(model,"{\"REQ\":\"ADDLINE\",\"HEIGHT\":\"4097\"}","INVALIDPARAM");
        bad(model,"{\"REQ\":\"SETSTYLE\",\"ID\":\"101\",\"BGCOLOR\":\"000000\",\"FGCOLOR\":\"#123456\"}","INVALIDPARAM");
        bad(model,"{\"REQ\":\"SETSTYLE\",\"ID\":\"101\"}","MISSINGPARAM");
        eq("123abc",model.snapshotAfter(-1).rows.get(2).items.get(0).bg);
        apply(model,"{\"REQ\":\"BLANK\"}");
        apply(model,"{\"REQ\":\"ADDBUTTON\",\"ID\":\"101\"}");
        eq(false,model.activeButton("101",button.token));
        model.reset(); eq("JAC 1.0",model.snapshotAfter(-1).title);

        eq("[100, 200, 100]",Arrays.toString(Allocation.split(400,new int[]{20,20,20},new double[]{1,2,1})));
        eq("[100, 50, 150]",Arrays.toString(Allocation.split(300,new int[]{100,50,20},new double[]{0,1,3})));
        eq("[100, 50, 50]",Arrays.toString(Allocation.split(200,new int[]{100,10,10},new double[]{1,1,1})));
        eq("[70, 80]",Arrays.toString(Allocation.split(100,new int[]{70,80},new double[]{1,1})));
        eq("[50, 50]",Arrays.toString(Allocation.split(100,new int[]{0,0},new double[]{Double.MAX_VALUE,Double.MAX_VALUE})));
        System.out.println("Android screen model/allocation: "+checks+" checks passed.");
    }
}
