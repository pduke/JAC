/*
 * JAC - JSON Automation Console
 * File: ScreenModel.java | Author: Paul Duke | Created: 2026-12-17
 * Transport- and Android-independent screen command model.
 * SPDX-License-Identifier: MIT
 */
package org.jac.console.application;

import org.jac.console.protocol.Protocol.ProtocolException;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.HashMap;
import java.util.Locale;

public final class ScreenModel {
    public enum Kind { TEXT, BUTTON, SWITCH, CHECK, EDIT, SEEK, HSPACE, VSPACE, LINE }
    private static final int LIMIT = 1024;
    private final ArrayList<MutableRow> rows = new ArrayList<>();
    private final Map<String, Item> ids = new HashMap<>();
    private long revision, structure, serial;
    private int count, width, height;
    private String title = ConsoleVersion.TITLE;

    public static final class Item {
        public final long token;
        public final Kind kind;
        public final String id, text, gravity, valign, size, fg, bg, border, height;
        public final double weight;
        public final boolean explicitGravity;
        public final Widget widget;
        private Item(long token, Kind kind, String id, String text, double weight,
                     String gravity, boolean explicitGravity, String valign, String size,
                     String fg, String bg, String border, String height) {
            this(token,kind,id,text,weight,gravity,explicitGravity,valign,size,fg,bg,border,height,null);
        }
        private Item(long token, Kind kind, String id, String text, double weight,
                     String gravity, boolean explicitGravity, String valign, String size,
                     String fg, String bg, String border, String height, Widget widget) {
            this.widget=widget;
            this.token=token; this.kind=kind; this.id=id; this.text=text; this.weight=weight;
            this.gravity=gravity; this.explicitGravity=explicitGravity; this.valign=valign;
            this.size=size; this.fg=fg; this.bg=bg; this.border=border; this.height=height;
        }
        private Item update(String text, String fg, String bg, String border) {
            return new Item(token, kind, id, text, weight, gravity, explicitGravity,
                    valign, size, fg, bg, border, height,widget);
        }
    }
    // Immutable value/configuration in snapshots; epoch changes only on SET.
    public static final class Widget {
        public final String value, committed, type;
        public final int limit, min, max, rate;
        public final boolean live;
        public final long epoch;
        Widget(String value,String committed,String type,int limit,int min,int max,int rate,boolean live,long epoch) {
            this.value=value; this.committed=committed; this.type=type; this.limit=limit;
            this.min=min; this.max=max; this.rate=rate; this.live=live; this.epoch=epoch;
        }
        Widget values(String value,String committed,boolean set) {
            return new Widget(value,committed,type,limit,min,max,rate,live,epoch+(set?1:0));
        }
    }
    public static final class OperatorAction {
        public final String id; public final long token, epoch;
        public final Map<String,String> reply;
        OperatorAction(Item item,Map<String,String> reply) {
            id=item.id; token=item.token; epoch=item.widget.epoch; this.reply=reply;
        }
    }
    private static Item withWidget(Item i,Widget w) {
        return new Item(i.token,i.kind,i.id,i.text,i.weight,i.gravity,i.explicitGravity,
                i.valign,i.size,i.fg,i.bg,i.border,i.height,w);
    }
    private static final class MutableRow {
        double weight;
        final ArrayList<Item> items = new ArrayList<>();
    }
    public static final class Row {
        public final double weight;
        public final List<Item> items;
        Row(MutableRow row) {
            weight = row.weight;
            items = Collections.unmodifiableList(new ArrayList<>(row.items));
        }
    }
    public static final class Snapshot {
        public final long revision, structure;
        public final String title;
        public final List<Row> rows;
        Snapshot(long revision, long structure, String title, List<Row> rows) {
            this.revision=revision; this.structure=structure; this.title=title;
            this.rows=Collections.unmodifiableList(rows);
        }
    }
    public ScreenModel() { reset(); }
    public synchronized void reset() { title=ConsoleVersion.TITLE; blank(); }
    private void blank() {
        rows.clear(); ids.clear(); rows.add(new MutableRow()); count=0;
        changed(true);
    }
    private void changed(boolean layout) { ++revision; if (layout) ++structure; }
    public synchronized Snapshot snapshotAfter(long previous) {
        if (previous == revision) return null;
        ArrayList<Row> copy = new ArrayList<>(rows.size());
        for (MutableRow row : rows) copy.add(new Row(row));
        return new Snapshot(revision, structure, title, copy);
    }
    public synchronized void dimensions(int w, int h) {
        width=Math.max(w,0); height=Math.max(h,0);
    }
    public synchronized boolean activeButton(String id, long token) {
        Item item=ids.get(id);
        return item!=null && item.kind==Kind.BUTTON && item.token==token;
    }

    public synchronized boolean activeWidget(String id,long token,long epoch) {
        Item item=ids.get(id);
        return item!=null && item.token==token && item.widget!=null && item.widget.epoch==epoch;
    }
    // The UI publishes current values even during editing/dragging so GET can read them.
    // Only completed edits or requested slider emissions produce an ACTION.
    public synchronized OperatorAction change(String id,long token,long epoch,String raw,boolean commit) {
        if (!activeWidget(id,token,epoch)) return null;
        Item item=ids.get(id); Widget w=item.widget;
        String value=raw;
        try {
            if (item.kind==Kind.EDIT) {
                value=editValue(w.type,raw,w.limit,!commit);
                if (value==null) {
                    if (commit && !w.value.equals(w.committed)) replace(item,withWidget(item,w.values(w.committed,w.committed,false)));
                    return null;
                }
            } else if (item.kind==Kind.SEEK) {
                int n=integer(raw); if (n<w.min || n>w.max) return null;
                value=Integer.toString(n);
            } else if (!"ON".equals(raw) && !"OFF".equals(raw)) return null;
        } catch (ProtocolException ex) { return null; }
        boolean emit=commit && !value.equals(w.committed);
        String committed=commit?value:w.committed;
        if (!value.equals(w.value) || !committed.equals(w.committed))
            replace(item,withWidget(item,w.values(value,committed,false)));
        return emit?new OperatorAction(item,widgetReply(item,value)):null;
    }
    public static String editValue(String type,String raw,int limit,boolean partial) {
        if (raw==null || raw.indexOf('\n')>=0 || raw.indexOf('\r')>=0 || raw.indexOf(0)>=0) return null;
        for (int i=0;i<raw.length();++i) {
            char c=raw.charAt(i);
            if (Character.isHighSurrogate(c)) {
                if (++i>=raw.length() || !Character.isLowSurrogate(raw.charAt(i))) return null;
            } else if (Character.isLowSurrogate(c)) return null;
        }
        String value="TEXT_UPPER".equals(type)?raw.toUpperCase(Locale.ROOT):raw;
        if (value.codePointCount(0,value.length())>limit) return null;
        if ("TEXT_NORMAL".equals(type)||"TEXT_UPPER".equals(type)||"PASSWORD".equals(type)||value.isEmpty()) return value;
        boolean signed=type.startsWith("SIGNED_"), decimal=type.endsWith("DECIMAL");
        String pattern=(signed?"[+-]?":"")+(decimal?"[0-9]*[.]?[0-9]*":"[0-9]*");
        return value.matches(pattern) && (partial || value.matches(".*[0-9].*"))?value:null;
    }
    private static int integer(String s) throws ProtocolException {
        try {
            if (s==null || !s.matches("[+-]?[0-9]+")) throw new NumberFormatException();
            long n=Long.parseLong(s); if (n< -2147483647L || n>2147483647L) throw new NumberFormatException();
            return (int)n;
        } catch (NumberFormatException ex) { throw error("INVALIDPARAM: invalid integer"); }
    }
    private static Map<String,String> widgetReply(Item i,String value) {
        Map<String,String> reply=action(i.id);
        reply.put(i.kind==Kind.EDIT?"TEXT":i.kind==Kind.SEEK?"LEVEL":"STATE",value);
        return reply;
    }
    private Map<String,String> widgetCommand(Map<String,String> o,String cmd,Kind kind) throws ProtocolException {
        boolean add=cmd.startsWith("ADD"), set=cmd.startsWith("SET");
        String field=kind==Kind.EDIT?"TEXT":kind==Kind.SEEK?"LEVEL":"STATE";
        if (!add) {
            allowed(o,set?new String[]{"ID",field}:new String[]{"ID"});
            Item i=lookup(o); requireKind(i,kind); Widget w=i.widget;
            if (!set) return widgetReply(i,w.value);
            String value=o.get(field); if (value==null) throw error("MISSINGPARAM: "+field+" required");
            if (kind==Kind.EDIT) {
                value=editValue(w.type,value,w.limit,false);
                if (value==null) throw error("INVALIDPARAM: invalid edit value or length");
            } else if (kind==Kind.SEEK) {
                int n=integer(value); if (n<w.min||n>w.max) throw error("INVALIDPARAM: LEVEL outside slider range");
                value=Integer.toString(n);
            } else if (!"ON".equals(value)&&!"OFF".equals(value)) throw error("INVALIDPARAM: invalid STATE");
            replace(i,withWidget(i,w.values(value,value,true))); return null;
        }
        if (kind==Kind.EDIT) allowed(o,"ID","TEXT","TYPE","LENGTH","GRAVITY","WEIGHT","VALIGN","SIZE","LOG");
        else if (kind==Kind.SEEK) allowed(o,"ID","MIN","MAX","LEVEL","LIVE","RATE","GRAVITY","WEIGHT","VALIGN");
        else allowed(o,"ID","TEXT","STATE","GRAVITY","WEIGHT","VALIGN","SIZE");
        String id=o.get("ID"); if (id==null) throw error("MISSINGPARAM: ID required");
        validId(id); if (ids.containsKey(id)) throw error("DUPLICATEID: ID already exists");
        String gravity=one(o,"GRAVITY","LEFT","LEFT","CENTER","RIGHT"), valign=one(o,"VALIGN","CENTER","TOP","CENTER","BOTTOM","FILL");
        String size=one(o,"SIZE","MEDIUM","SMALL","MEDIUM","LARGE"); double w=weight(o);
        String label=o.getOrDefault("TEXT",""), value, type="TEXT_NORMAL";
        int limit=8192,min=0,max=100,rate=10; boolean live=true;
        if (kind==Kind.EDIT) {
            type=one(o,"TYPE","TEXT_NORMAL","TEXT_NORMAL","TEXT_UPPER","INTEGER","SIGNED_INTEGER","DECIMAL","SIGNED_DECIMAL","PASSWORD");
            one(o,"LOG",type.equals("PASSWORD")?"NO":"YES","YES","NO");
            String l=o.getOrDefault("LENGTH","8192");
            if (!l.matches("[0-9]+") || (limit=integer(l))<1 || limit>8192) throw error("INVALIDPARAM: LENGTH outside 1..8192");
            value=editValue(type,label,limit,false); if (value==null) throw error("INVALIDPARAM: invalid edit value or length");
            label="";
        } else if (kind==Kind.SEEK) {
            min=integer(o.getOrDefault("MIN","0")); max=integer(o.getOrDefault("MAX","100"));
            if (min>=max) throw error("INVALIDPARAM: MIN must be less than MAX");
            int n=integer(o.getOrDefault("LEVEL",Integer.toString(min)));
            if (n<min||n>max) throw error("INVALIDPARAM: LEVEL outside slider range");
            rate=integer(o.getOrDefault("RATE","10")); if (rate<1||rate>1000) throw error("INVALIDPARAM: RATE outside 1..1000");
            live=one(o,"LIVE","ON","ON","OFF").equals("ON"); value=Integer.toString(n);
        } else value=one(o,"STATE","OFF","ON","OFF");
        capacity(1,0);
        Item item=new Item(++serial,kind,id,label,w,gravity,o.containsKey("GRAVITY"),valign,size,"DEFAULT","DEFAULT","DEFAULT",null,
                new Widget(value,value,type,limit,min,max,rate,live,0));
        append(item); return null;
    }

    // Returns a reply only for GET commands; a failed request changes no state.
    public synchronized Map<String,String> apply(Map<String,String> o) throws ProtocolException {
        String cmd=o.get("REQ");
        if (cmd==null) throw error("INVALIDPARAM: REQ required");
        switch (cmd) {
            case "BLANK":
                allowed(o); blank(); return null;
            case "NEWLINE":
                allowed(o,"WEIGHT");
                double rowWeight=weight(o);
                capacity(0,1);
                current().weight=rowWeight;
                rows.add(new MutableRow()); changed(true); return null;
            case "ADDSPACE": case "ADDLINE":
                boolean line=cmd.equals("ADDLINE");
                allowed(o,line ? new String[]{"HEIGHT"} : new String[]{"HEIGHT","WEIGHT"});
                if (o.containsKey("WEIGHT")) {
                    if (o.containsKey("HEIGHT")) throw error("INVALIDPARAM: HEIGHT and WEIGHT are mutually exclusive");
                    double w=weight(o); capacity(1,0);
                    append(new Item(++serial,Kind.HSPACE,null,"",w,"LEFT",false,"FILL","MEDIUM",
                            "DEFAULT","DEFAULT","DEFAULT",null));
                } else {
                    String h=o.getOrDefault("HEIGHT",line?"1":"MEDIUM");
                    validHeight(h);
                    // A spacer/divider is its own row; subsequent controls start a new row.
                    int extra=current().items.isEmpty()?1:2;
                    capacity(1,extra);
                    if (!current().items.isEmpty()) rows.add(new MutableRow());
                    append(new Item(++serial,line?Kind.LINE:Kind.VSPACE,null,"",0,"LEFT",false,"FILL",
                            "MEDIUM","DEFAULT","DEFAULT","DEFAULT",h));
                    rows.add(new MutableRow()); changed(true);
                }
                return null;
            case "ADDTEXT": case "ADDBUTTON":
                allowed(o,"ID","TEXT","GRAVITY","WEIGHT","VALIGN","SIZE","FGCOLOR","BGCOLOR","BORDERCOLOR");
                boolean button=cmd.equals("ADDBUTTON");
                String id=o.get("ID");
                if (button && id==null) throw error("MISSINGPARAM: ID required");
                if (id!=null) {
                    validId(id);
                    if (ids.containsKey(id)) throw error("DUPLICATEID: ID already exists");
                }
                String gravity=one(o,"GRAVITY","LEFT","LEFT","CENTER","RIGHT");
                String valign=one(o,"VALIGN","CENTER","TOP","CENTER","BOTTOM","FILL");
                String size=one(o,"SIZE","MEDIUM","SMALL","MEDIUM","LARGE");
                double w=weight(o);
                String fg=color(o,"FGCOLOR","DEFAULT"), bg=color(o,"BGCOLOR","DEFAULT"), border=color(o,"BORDERCOLOR","DEFAULT");
                capacity(1,0);
                Item item=new Item(++serial,button?Kind.BUTTON:Kind.TEXT,id,o.getOrDefault("TEXT",""),w,
                        gravity,o.containsKey("GRAVITY"),valign,size,fg,bg,border,null);
                append(item); return null;
            case "SETTEXT": case "SETBUTTON":
                allowed(o,"ID","TEXT");
                if (!o.containsKey("TEXT")) throw error("MISSINGPARAM: TEXT required");
                Item target=lookup(o);
                requireKind(target,cmd.equals("SETBUTTON")?Kind.BUTTON:Kind.TEXT);
                replace(target,target.update(o.get("TEXT"),target.fg,target.bg,target.border)); return null;
            case "GETBUTTON":
                allowed(o,"ID");
                Item selected=lookup(o);
                requireKind(selected,Kind.BUTTON);
                Map<String,String> action=action(selected.id);
                action.put("TEXT",selected.text); return action;
            case "ADDSWITCH": case "SETSWITCH": case "GETSWITCH": return widgetCommand(o,cmd,Kind.SWITCH);
            case "ADDCHECK": case "SETCHECK": case "GETCHECK": return widgetCommand(o,cmd,Kind.CHECK);
            case "ADDEDIT": case "SETEDIT": case "GETEDIT": return widgetCommand(o,cmd,Kind.EDIT);
            case "ADDSEEK": case "SETSEEK": case "GETSEEK": return widgetCommand(o,cmd,Kind.SEEK);
            case "SETSTYLE":
                allowed(o,"ID","FGCOLOR","BGCOLOR","BORDERCOLOR");
                if (!o.containsKey("FGCOLOR") && !o.containsKey("BGCOLOR") && !o.containsKey("BORDERCOLOR"))
                    throw error("MISSINGPARAM: at least one style field required");
                Item styled=lookup(o);
                if (styled.kind!=Kind.TEXT && styled.kind!=Kind.BUTTON) throw error("INVALIDCONTROL: incompatible control type");
                String f=color(o,"FGCOLOR",styled.fg), b=color(o,"BGCOLOR",styled.bg), c=color(o,"BORDERCOLOR",styled.border);
                replace(styled,styled.update(styled.text,f,b,c)); return null;
            case "SETTITLE":
                allowed(o,"TITLE");
                if (!o.containsKey("TITLE")) throw error("MISSINGPARAM: TITLE required");
                title=o.get("TITLE"); changed(false); return null;
            case "GETCONSOLE":
                allowed(o);
                Map<String,String> reply=new LinkedHashMap<>();
                reply.put("REP","GETCONSOLE"); reply.put("PLATFORM","ANDROID"); reply.put("VERSION",ConsoleVersion.VERSION);
                reply.put("WIDTH",Integer.toString(width)); reply.put("HEIGHT",Integer.toString(height)); return reply;
            default: throw error("UNKNOWNREQ: command not implemented or unrecognized");
        }
    }

    public static Map<String,String> action(String id) {
        Map<String,String> fields=new LinkedHashMap<>();
        fields.put("REP","ACTION"); fields.put("ID",id); return fields;
    }
    private MutableRow current() { return rows.get(rows.size()-1); }
    private void capacity(int items, int extraRows) throws ProtocolException {
        if (count+items>LIMIT || rows.size()+extraRows>LIMIT)
            throw error("INTERNAL: screen capacity exceeded");
    }
    private void append(Item item) {
        current().items.add(item); ++count;
        if (item.id!=null) ids.put(item.id,item);
        changed(true);
    }
    private void replace(Item old, Item next) {
        for (MutableRow row : rows) {
            int i=row.items.indexOf(old);
            if (i>=0) { row.items.set(i,next); break; }
        }
        ids.put(next.id,next); changed(false);
    }
    private Item lookup(Map<String,String> o) throws ProtocolException {
        String id=o.get("ID");
        if (id==null) throw error("MISSINGPARAM: ID required");
        validId(id);
        Item item=ids.get(id);
        if (item==null) throw error("UNKNOWNID: control not found");
        return item;
    }
    private static void requireKind(Item item, Kind kind) throws ProtocolException {
        if (item.kind!=kind) throw error("INVALIDCONTROL: incompatible control type");
    }
    private static void allowed(Map<String,String> o,String... fields) throws ProtocolException {
        for (String key:o.keySet())
            if (!key.equals("REQ") && !Arrays.asList(fields).contains(key)) throw error("INVALIDPARAM: unexpected field");
    }
    private static String one(Map<String,String> o,String key,String def,String... values) throws ProtocolException {
        String value=o.getOrDefault(key,def);
        if (!Arrays.asList(values).contains(value)) throw error("INVALIDPARAM: invalid "+key);
        return value;
    }
    private static void validId(String id) throws ProtocolException {
        if (!id.matches("[1-9][0-9]*")) throw error("INVALIDPARAM: invalid ID");
    }
    private static double weight(Map<String,String> o) throws ProtocolException {
        String value=o.getOrDefault("WEIGHT","0");
        try {
            if (!value.matches("[+\\-]?(?:[0-9]+(?:\\.[0-9]*)?|\\.[0-9]+)(?:[eE][+\\-]?[0-9]+)?"))
                throw new NumberFormatException();
            double number=Double.parseDouble(value);
            if (!Double.isFinite(number) || number<0) throw new NumberFormatException();
            return number;
        } catch (NumberFormatException ex) { throw error("INVALIDPARAM: invalid WEIGHT"); }
    }
    private static void validHeight(String value) throws ProtocolException {
        if (Arrays.asList("SMALL","MEDIUM","LARGE").contains(value)) return;
        try {
            if (!value.matches("[0-9]+") || Integer.parseInt(value)>4096) throw new NumberFormatException();
        } catch (NumberFormatException ex) { throw error("INVALIDPARAM: invalid HEIGHT"); }
    }
    private static String color(Map<String,String> o,String key,String def) throws ProtocolException {
        String value=o.getOrDefault(key,def);
        if (!value.equals("DEFAULT") && !value.matches("[0-9a-fA-F]{6}"))
            throw error("INVALIDPARAM: style color must be six hexadecimal digits or DEFAULT");
        return value;
    }
    private static ProtocolException error(String text) { return new ProtocolException(text); }
}
