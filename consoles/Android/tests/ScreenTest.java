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
    private static ScreenModel.Item item(ScreenModel m,String id) {
        for (ScreenModel.Row row:m.snapshotAfter(-1).rows) for (ScreenModel.Item i:row.items)
            if (id.equals(i.id)) return i;
        throw new AssertionError("Missing "+id);
    }
    private static void widgets(ScreenModel m) throws Exception {
        apply(m,"{\"REQ\":\"BLANK\"}");
        apply(m,"{\"REQ\":\"ADDSWITCH\",\"ID\":\"10\",\"TEXT\":\"Auto\",\"STATE\":\"ON\"}");
        ScreenModel.Item sw=item(m,"10"); eq(ScreenModel.Kind.SWITCH,sw.kind);
        eq("ON",apply(m,"{\"REQ\":\"GETSWITCH\",\"ID\":\"10\"}").get("STATE"));
        eq("OFF",m.change(sw.id,sw.token,sw.widget.epoch,"OFF",true).reply.get("STATE"));
        eq(true,m.change(sw.id,sw.token,sw.widget.epoch,"OFF",true)==null);
        apply(m,"{\"REQ\":\"SETSWITCH\",\"ID\":\"10\",\"STATE\":\"ON\"}");
        eq(false,m.activeWidget(sw.id,sw.token,sw.widget.epoch));
        bad(m,"{\"REQ\":\"SETSWITCH\",\"ID\":\"10\",\"STATE\":\"YES\"}","INVALIDPARAM");
        bad(m,"{\"REQ\":\"SETSTYLE\",\"ID\":\"10\",\"FGCOLOR\":\"FFFFFF\"}","INVALIDCONTROL");
        apply(m,"{\"REQ\":\"ADDCHECK\",\"ID\":\"11\"}"); eq("OFF",apply(m,"{\"REQ\":\"GETCHECK\",\"ID\":\"11\"}").get("STATE"));
        bad(m,"{\"REQ\":\"GETSWITCH\",\"ID\":\"11\"}","INVALIDCONTROL");
        apply(m,"{\"REQ\":\"ADDEDIT\",\"ID\":\"12\",\"TEXT\":\"07:00\",\"LENGTH\":\"5\"}");
        ScreenModel.Item edit=item(m,"12"); eq(ScreenModel.Kind.EDIT,edit.kind);
        eq(true,m.change(edit.id,edit.token,edit.widget.epoch,"08:30",false)==null);
        eq("08:30",apply(m,"{\"REQ\":\"GETEDIT\",\"ID\":\"12\"}").get("TEXT"));
        eq("08:30",m.change(edit.id,edit.token,edit.widget.epoch,"08:30",true).reply.get("TEXT"));
        eq(true,m.change(edit.id,edit.token,edit.widget.epoch,"08:30",true)==null);
        bad(m,"{\"REQ\":\"SETEDIT\",\"ID\":\"12\",\"TEXT\":\"abcdef\"}","INVALIDPARAM");
        eq("SS",ScreenModel.editValue("TEXT_UPPER","ß",2,false));
        eq(true,ScreenModel.editValue("TEXT_UPPER","ß",1,false)==null);
        eq("🙂",ScreenModel.editValue("TEXT_NORMAL","🙂",1,false));
        eq("-.",ScreenModel.editValue("SIGNED_DECIMAL","-.",5,true));
        eq(true,ScreenModel.editValue("SIGNED_DECIMAL","-.",5,false)==null);
        eq(true,ScreenModel.editValue("INTEGER","-1",5,false)==null);
        eq(true,ScreenModel.editValue("TEXT_NORMAL","a\nb",5,false)==null);
        apply(m,"{\"REQ\":\"ADDEDIT\",\"ID\":\"13\",\"TYPE\":\"SIGNED_INTEGER\",\"TEXT\":\"-3\"}");
        ScreenModel.Item num=item(m,"13"); m.change(num.id,num.token,num.widget.epoch,"-",false);
        eq("-",apply(m,"{\"REQ\":\"GETEDIT\",\"ID\":\"13\"}").get("TEXT"));
        eq(true,m.change(num.id,num.token,num.widget.epoch,"-",true)==null);
        eq("-3",apply(m,"{\"REQ\":\"GETEDIT\",\"ID\":\"13\"}").get("TEXT"));
        apply(m,"{\"REQ\":\"ADDSEEK\",\"ID\":\"14\",\"MIN\":\"-2147483647\",\"MAX\":\"2147483647\",\"LEVEL\":\"0\",\"LIVE\":\"OFF\",\"RATE\":\"5\"}");
        ScreenModel.Item seek=item(m,"14"); eq(false,seek.widget.live); eq(5,seek.widget.rate);
        eq(true,m.change(seek.id,seek.token,seek.widget.epoch,"25",false)==null);
        eq("25",apply(m,"{\"REQ\":\"GETSEEK\",\"ID\":\"14\"}").get("LEVEL"));
        eq("25",m.change(seek.id,seek.token,seek.widget.epoch,"25",true).reply.get("LEVEL"));
        eq(true,m.change(seek.id,seek.token,seek.widget.epoch,"25",true)==null);
        bad(m,"{\"REQ\":\"SETSEEK\",\"ID\":\"14\",\"LEVEL\":\"2147483648\"}","INVALIDPARAM");
        bad(m,"{\"REQ\":\"ADDSEEK\",\"ID\":\"15\",\"MIN\":\"100\",\"MAX\":\"100\"}","INVALIDPARAM");
        bad(m,"{\"REQ\":\"ADDSEEK\",\"ID\":\"15\",\"RATE\":\"0\"}","INVALIDPARAM");
        apply(m,"{\"REQ\":\"SETSEEK\",\"ID\":\"14\",\"LEVEL\":\"50\"}");
        eq(false,m.activeWidget(seek.id,seek.token,seek.widget.epoch));
        eq("50",apply(m,"{\"REQ\":\"GETSEEK\",\"ID\":\"14\"}").get("LEVEL"));
        apply(m,"{\"REQ\":\"BLANK\"}"); eq(false,m.activeWidget(edit.id,edit.token,edit.widget.epoch));
    }
    public static void main(String[] args) throws Exception {
        ScreenModel model=new ScreenModel();
        model.dimensions(360,640);
        Map<String,String> console=apply(model,"{\"REQ\":\"GETCONSOLE\"}");
        eq(ConsoleVersion.VERSION,console.get("VERSION"));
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
        model.reset(); eq(ConsoleVersion.TITLE,model.snapshotAfter(-1).title);

        eq("[100, 200, 100]",Arrays.toString(Allocation.split(400,new int[]{20,20,20},new double[]{1,2,1})));
        eq("[100, 50, 150]",Arrays.toString(Allocation.split(300,new int[]{100,50,20},new double[]{0,1,3})));
        eq("[100, 50, 50]",Arrays.toString(Allocation.split(200,new int[]{100,10,10},new double[]{1,1,1})));
        eq("[70, 80]",Arrays.toString(Allocation.split(100,new int[]{70,80},new double[]{1,1})));
        eq("[50, 50]",Arrays.toString(Allocation.split(100,new int[]{0,0},new double[]{Double.MAX_VALUE,Double.MAX_VALUE})));
        widgets(model);
        System.out.println("Android screen model/allocation: "+checks+" checks passed.");
    }
}
