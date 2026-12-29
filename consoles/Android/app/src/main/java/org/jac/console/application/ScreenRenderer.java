/*
 * JAC - JSON Automation Console
 * File: ScreenRenderer.java | Author: Paul Duke | Created: 2026-12-17
 * Native Android Views for the Phase 6D screen model.
 * SPDX-License-Identifier: MIT
 */
package org.jac.console.application;

import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.Color;
import android.graphics.drawable.Drawable;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.view.Gravity;
import android.view.inputmethod.EditorInfo;
import android.text.Editable;
import android.text.InputType;
import android.text.TextWatcher;
import android.os.SystemClock;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.Switch;
import android.widget.CheckBox;
import android.widget.CompoundButton;
import android.widget.EditText;
import android.widget.SeekBar;
import android.widget.FrameLayout;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.util.ArrayList;
import java.util.List;
import java.util.HashMap;
import java.util.Map;

public final class ScreenRenderer {
    public interface PressHandler {
        void press(String id,long token);
        void change(String id,long token,long epoch,String value,boolean commit);
    }
    private final LinearLayout page;
    private final Context context;
    private final PressHandler handler;
    private final Map<Long, Control> controls=new HashMap<>();
    private long layout=-1;
    private AppTheme theme=AppTheme.NORMAL;
    private final Drawable defaultPageBackground;
    private final List<View> dividers=new ArrayList<>();
    private static final class Control {
        final View view;
        final Drawable defaultBackground, defaultCursor;
        final ColorStateList defaultText, defaultBackgroundTint, defaultButtonTint,
            defaultThumbTint, defaultTrackTint, defaultProgressTint, defaultProgressBackgroundTint,
            defaultHint;
        final int defaultHighlight;
        ScreenModel.Item item;
        boolean applying, disposed, dragging;
        String localValue="";
        long lastEmit;
        Runnable pending;
        Control(View view) {
            this.view=view; defaultBackground=view.getBackground();
            defaultText=view instanceof TextView?((TextView)view).getTextColors():null;
            defaultBackgroundTint=view.getBackgroundTintList();
            defaultButtonTint=view instanceof CompoundButton?((CompoundButton)view).getButtonTintList():null;
            defaultThumbTint=view instanceof Switch?((Switch)view).getThumbTintList():
                view instanceof SeekBar?((SeekBar)view).getThumbTintList():null;
            defaultTrackTint=view instanceof Switch?((Switch)view).getTrackTintList():null;
            defaultProgressTint=view instanceof SeekBar?((SeekBar)view).getProgressTintList():null;
            defaultProgressBackgroundTint=view instanceof SeekBar?((SeekBar)view).getProgressBackgroundTintList():null;
            defaultHint=view instanceof EditText?((EditText)view).getHintTextColors():null;
            defaultHighlight=view instanceof EditText?((EditText)view).getHighlightColor():0;
            defaultCursor=view instanceof EditText && android.os.Build.VERSION.SDK_INT>=29?
                ((EditText)view).getTextCursorDrawable():null;
        }
    }

    public ScreenRenderer(LinearLayout page, PressHandler handler) {
        this.page=page; context=page.getContext(); this.handler=handler;
        defaultPageBackground=page.getBackground();
    }
    public void setTheme(AppTheme next) {
        if (next==null) next=AppTheme.NORMAL;
        if (theme==next) return;
        theme=next;
        if (theme==AppTheme.NORMAL) page.setBackground(defaultPageBackground);
        else page.setBackgroundColor(theme.background);
        for (View divider:dividers) divider.setBackgroundColor(dividerColor());
        // Change only appearance: keep View identity, focus, editor contents,
        // slider gesture, model token/epoch, and connection untouched.
        for (Control c:controls.values()) if (c.item!=null) applyAppearance(c,c.item);
    }
    private int dividerColor() {
        return theme==AppTheme.NORMAL?Color.DKGRAY:theme.border;
    }
    public void clear() {
        for (Control c:controls.values()) { c.disposed=true; cancelSeek(c); }
        page.removeAllViews(); controls.clear(); dividers.clear(); layout=-1;
    }
    public void render(ScreenModel.Snapshot screen) {
        if (layout!=screen.structure) {
            clear();
            double maxWeight=0;
            for (ScreenModel.Row row:screen.rows) maxWeight=Math.max(maxWeight,row.weight);
            for (ScreenModel.Row row:screen.rows) addRow(row,maxWeight);
            layout=screen.structure;
        } else {
            for (ScreenModel.Row row:screen.rows)
                for (ScreenModel.Item item:row.items) {
                    Control control=controls.get(item.token);
                    if (control!=null && control.item!=item) apply(control,item);
                }
        }
    }

    private void addRow(ScreenModel.Row model,double maxWeight) {
        if (model.items.isEmpty()) return;
        if (model.items.size()==1) {
            ScreenModel.Item item=model.items.get(0);
            if (item.kind==ScreenModel.Kind.VSPACE || item.kind==ScreenModel.Kind.LINE) {
                addVertical(item); return;
            }
        }
        HorizontalScrollView scroll=new HorizontalScrollView(context);
        scroll.setFillViewport(true);
        scroll.setHorizontalScrollBarEnabled(true);
        scroll.setClipToPadding(false);
        WeightedRow row=new WeightedRow(context);
        for (ScreenModel.Item item:model.items) {
            FrameLayout cell=new FrameLayout(context);
            if (item.kind!=ScreenModel.Kind.HSPACE) {
                boolean button=item.kind==ScreenModel.Kind.BUTTON;
                View view;
                switch (item.kind) {
                    case BUTTON: view=new Button(context); break;
                    case SWITCH: view=new Switch(context); break;
                    case CHECK: view=new CheckBox(context); break;
                    case EDIT: view=new EditText(context); break;
                    case SEEK: view=new SeekBar(context); break;
                    default: view=new TextView(context);
                }
                if (view instanceof TextView) {
                    TextView text=(TextView)view;
                    text.setSingleLine(true); text.setEllipsize(null); text.setTextSize(size(item.size));
                    if (button) {
                        Button b=(Button)text;
                        b.setAllCaps(false); b.setMinWidth(0); b.setMinimumWidth(dp(48));
                        b.setMinHeight(0); b.setMinimumHeight(dp(46));
                        b.setPadding(dp(5),dp(4),dp(5),dp(4));
                        b.setOnClickListener(v->{ finishFocusedEdit(); handler.press(item.id,item.token); });
                        b.setGravity(Gravity.CENTER);
                    } else if (item.kind==ScreenModel.Kind.TEXT) {
                        text.setPadding(dp(2),dp(1),dp(2),dp(1));
                        text.setGravity(Gravity.CENTER_VERTICAL|horizontal(item.gravity));
                        text.setTextColor(Color.BLACK);
                    } else {
                        text.setGravity(Gravity.CENTER_VERTICAL|horizontal(item.gravity));
                        text.setMinHeight(dp(44));
                    }
                }
                if (view instanceof SeekBar) { view.setMinimumWidth(dp(120)); view.setMinimumHeight(dp(44)); }
                boolean fillWidth=button?(item.weight>0&&!item.explicitGravity):item.kind==ScreenModel.Kind.TEXT || item.weight>0 || item.kind==ScreenModel.Kind.EDIT || item.kind==ScreenModel.Kind.SEEK;
                int gravity=(button?horizontal(item.explicitGravity?item.gravity:"CENTER"):horizontal(item.gravity))|vertical(item.valign);
                FrameLayout.LayoutParams controlParams=new FrameLayout.LayoutParams(fillWidth?-1:-2,
                        "FILL".equals(item.valign)?-1:-2,gravity);
                if (button) controlParams.setMargins(dp(1),dp(1),dp(1),dp(1));
                cell.addView(view,controlParams);
                Control control=new Control(view);
                controls.put(item.token,control);
                if (item.widget!=null) bindWidget(control,item);
                apply(control,item);
            }
            row.addCell(cell,item.weight);
        }
        scroll.addView(row,new HorizontalScrollView.LayoutParams(-2,-1));
        page.addView(scroll,new LinearLayout.LayoutParams(-1,-2,maxWeight>0?(float)(model.weight/maxWeight):0f));
    }

    private void addVertical(ScreenModel.Item item) {
        boolean named=!item.height.matches("[0-9]+");
        int h;
        if (named) {
            TextView sample=new TextView(context);
            sample.setTextSize(size(item.height));
            h=sample.getLineHeight();
        } else h=dp(Integer.parseInt(item.height));
        FrameLayout area=new FrameLayout(context);
        if (item.kind==ScreenModel.Kind.LINE && h>0) {
            View divider=new View(context);
            divider.setBackgroundColor(dividerColor());
            dividers.add(divider);
            area.addView(divider,new FrameLayout.LayoutParams(-1,named?dp(1):h,Gravity.CENTER_VERTICAL));
        }
        page.addView(area,new LinearLayout.LayoutParams(-1,h));
    }

    private void finishFocusedEdit() {
        View focused=page.findFocus();
        if (focused instanceof EditText) {
            for (Control c:controls.values()) if (c.view==focused) {
                change(c,((EditText)focused).getText().toString(),true); break;
            }
            focused.clearFocus();
        }
    }
    private boolean usable(Control c) { return !c.disposed && !c.applying && c.item!=null; }
    private void change(Control c,String value,boolean commit) {
        if (usable(c)) handler.change(c.item.id,c.item.token,c.item.widget.epoch,value,commit);
    }
    private static int inputType(String type) {
        switch (type) {
            case "PASSWORD": return InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_VARIATION_PASSWORD;
            case "INTEGER": return InputType.TYPE_CLASS_NUMBER;
            case "SIGNED_INTEGER": return InputType.TYPE_CLASS_NUMBER|InputType.TYPE_NUMBER_FLAG_SIGNED;
            case "DECIMAL": return InputType.TYPE_CLASS_NUMBER|InputType.TYPE_NUMBER_FLAG_DECIMAL;
            case "SIGNED_DECIMAL": return InputType.TYPE_CLASS_NUMBER|InputType.TYPE_NUMBER_FLAG_SIGNED|InputType.TYPE_NUMBER_FLAG_DECIMAL;
            default: return InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS;
        }
    }
    private void editReplace(Control c,EditText view,String text) {
        if (view.getText().toString().equals(text)) return;
        boolean previous=c.applying; c.applying=true;
        int cursor=Math.max(0,view.getSelectionStart());
        view.setText(text); view.setSelection(Math.min(cursor,text.length())); c.applying=previous;
    }
    private static int seekMax(ScreenModel.Widget w) {
        return (int)Math.min((long)w.max-w.min,Integer.MAX_VALUE);
    }
    private static int progress(ScreenModel.Widget w,int level) {
        long span=(long)w.max-w.min, max=seekMax(w);
        return (int)((((long)level-w.min)*max+span/2)/span);
    }
    private static String seekValue(ScreenModel.Widget w,int progress) {
        long span=(long)w.max-w.min, max=seekMax(w);
        return Long.toString(w.min+((long)progress*span+max/2)/max);
    }
    private void cancelSeek(Control c) {
        if (c.pending!=null) { c.view.removeCallbacks(c.pending); c.pending=null; }
    }
    private void emitSeek(Control c) {
        cancelSeek(c);
        if (!usable(c)) return;
        c.lastEmit=SystemClock.uptimeMillis();
        change(c,seekValue(c.item.widget,((SeekBar)c.view).getProgress()),true);
    }
    private void seekMoved(Control c) {
        if (!usable(c)) return;
        ScreenModel.Widget w=c.item.widget;
        change(c,seekValue(w,((SeekBar)c.view).getProgress()),false);
        if (!c.dragging) { emitSeek(c); return; }
        if (!w.live) return;
        long remaining=(1000L+w.rate-1)/w.rate-(SystemClock.uptimeMillis()-c.lastEmit);
        if (remaining<=0) emitSeek(c);
        else if (c.pending==null) {
            c.pending=()->{ c.pending=null; emitSeek(c); };
            c.view.postDelayed(c.pending,remaining);
        }
    }
    private void bindWidget(Control c,ScreenModel.Item item) {
        if (c.view instanceof CompoundButton) {
            ((CompoundButton)c.view).setOnCheckedChangeListener((v,checked)->{
                if (usable(c)) { finishFocusedEdit(); change(c,checked?"ON":"OFF",true); }
            });
        } else if (c.view instanceof EditText) {
            EditText edit=(EditText)c.view;
            edit.setSingleLine(true); edit.setInputType(inputType(item.widget.type));
            if ("PASSWORD".equals(item.widget.type)) edit.setTransformationMethod(android.text.method.PasswordTransformationMethod.getInstance());
            edit.setImeOptions(EditorInfo.IME_ACTION_DONE); edit.setMinEms(Math.min(item.widget.limit,12));
            edit.addTextChangedListener(new TextWatcher() {
                public void beforeTextChanged(CharSequence s,int start,int count,int after) {}
                public void onTextChanged(CharSequence s,int start,int before,int count) {}
                public void afterTextChanged(Editable text) {
                    if (!usable(c)) return;
                    ScreenModel.Widget w=c.item.widget;
                    String value=ScreenModel.editValue(w.type,text.toString(),w.limit,true);
                    if (value==null) { editReplace(c,edit,c.localValue); return; }
                    c.localValue=value; editReplace(c,edit,value); change(c,value,false);
                }
            });
            edit.setOnFocusChangeListener((v,focused)->{ if (!focused) change(c,edit.getText().toString(),true); });
            edit.setOnEditorActionListener((v,action,event)->{
                if (action==EditorInfo.IME_ACTION_DONE || (event!=null && event.getKeyCode()==android.view.KeyEvent.KEYCODE_ENTER && event.getAction()==android.view.KeyEvent.ACTION_DOWN)) {
                    change(c,edit.getText().toString(),true); edit.clearFocus(); return true;
                }
                return false;
            });
        } else if (c.view instanceof SeekBar) {
            SeekBar seek=(SeekBar)c.view;
            seek.setMax(seekMax(item.widget));
            seek.setOnTouchListener((v,event)->{
                int action=event.getActionMasked();
                if (action==android.view.MotionEvent.ACTION_DOWN) {
                    finishFocusedEdit(); v.getParent().requestDisallowInterceptTouchEvent(true);
                } else if (action==android.view.MotionEvent.ACTION_UP || action==android.view.MotionEvent.ACTION_CANCEL) {
                    v.getParent().requestDisallowInterceptTouchEvent(false);
                }
                return false;
            });
            seek.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
                public void onStartTrackingTouch(SeekBar bar) { if (usable(c)) c.dragging=true; }
                public void onProgressChanged(SeekBar bar,int progress,boolean user) { if (user) seekMoved(c); }
                public void onStopTrackingTouch(SeekBar bar) { if (usable(c)) { c.dragging=false; emitSeek(c); } }
            });
        }
    }
    private void applyWidget(Control c,ScreenModel.Item item) {
        ScreenModel.Widget w=item.widget;
        boolean set=c.item==null || c.item.widget.epoch!=w.epoch;
        c.applying=true;
        try {
            if (set) { cancelSeek(c); c.dragging=false; c.lastEmit=0; }
            if (c.view instanceof CompoundButton) {
                CompoundButton b=(CompoundButton)c.view;
                b.setText(item.text); b.setChecked(w.value.equals("ON"));
            } else if (c.view instanceof EditText) {
                c.localValue=w.value; editReplace(c,(EditText)c.view,w.value);
                if (set) ((EditText)c.view).setSelection(w.value.length());
            } else if (c.view instanceof SeekBar) {
                SeekBar seek=(SeekBar)c.view; int n=progress(w,Integer.parseInt(w.value));
                if (seek.getProgress()!=n) seek.setProgress(n);
            }
            c.item=item;
        } finally { c.applying=false; }
    }
    private void apply(Control control,ScreenModel.Item item) {
        ScreenModel.Item previous=control.item;
        if (item.widget!=null) {
            applyWidget(control,item);
            if (previous==null) applyAppearance(control,item);
            return;
        }
        TextView view=(TextView)control.view;
        if (previous==null || !previous.text.equals(item.text)) view.setText(item.text);
        if (previous==null || !previous.fg.equals(item.fg) ||
                !previous.bg.equals(item.bg) || !previous.border.equals(item.border))
            applyAppearance(control,item);
        control.item=item;
    }
    private ColorStateList checkedColors() {
        return new ColorStateList(new int[][]{new int[]{android.R.attr.state_checked},new int[]{}},
            new int[]{theme.accent,theme.border});
    }
    private void applyAppearance(Control control,ScreenModel.Item item) {
        View nativeView=control.view;
        boolean normal=theme==AppTheme.NORMAL;
        if (item.widget!=null) {
            if (nativeView instanceof TextView) ((TextView)nativeView).setTextColor(normal?
                control.defaultText:ColorStateList.valueOf(theme.foreground));
            if (nativeView instanceof EditText) {
                EditText edit=(EditText)nativeView;
                edit.setBackgroundTintList(normal?control.defaultBackgroundTint:ColorStateList.valueOf(theme.border));
                edit.setHintTextColor(normal?control.defaultHint:ColorStateList.valueOf(theme.border));
                edit.setHighlightColor(normal?control.defaultHighlight:(theme.accent&0x00ffffff)|0x66000000);
                if (android.os.Build.VERSION.SDK_INT>=29) {
                    if (normal) edit.setTextCursorDrawable(control.defaultCursor);
                    else {
                        GradientDrawable cursor=new GradientDrawable();
                        cursor.setColor(theme.accent); cursor.setSize(dp(2),dp(24));
                        edit.setTextCursorDrawable(cursor);
                    }
                }
            } else if (nativeView instanceof Switch) {
                Switch sw=(Switch)nativeView;
                sw.setThumbTintList(normal?control.defaultThumbTint:new ColorStateList(
                    new int[][]{new int[]{android.R.attr.state_checked},new int[]{}},
                    new int[]{theme.accentText,theme.buttonText}));
                sw.setTrackTintList(normal?control.defaultTrackTint:new ColorStateList(
                    new int[][]{new int[]{android.R.attr.state_checked},new int[]{}},
                    new int[]{theme.accent,theme.button}));
            } else if (nativeView instanceof CompoundButton) {
                ((CompoundButton)nativeView).setButtonTintList(normal?control.defaultButtonTint:checkedColors());
            } else if (nativeView instanceof SeekBar) {
                SeekBar seek=(SeekBar)nativeView;
                seek.setThumbTintList(normal?control.defaultThumbTint:ColorStateList.valueOf(theme.foreground));
                seek.setProgressTintList(normal?control.defaultProgressTint:ColorStateList.valueOf(theme.accent));
                seek.setProgressBackgroundTintList(normal?control.defaultProgressBackgroundTint:ColorStateList.valueOf(theme.border));
            }
            return;
        }
        TextView view=(TextView)nativeView;
        boolean button=item.kind==ScreenModel.Kind.BUTTON;
        int defaultFg=button?theme.buttonText:theme.foreground;
        view.setTextColor(normal && item.fg.equals("DEFAULT")?control.defaultText:
            ColorStateList.valueOf(AppTheme.color(item.fg,defaultFg)));
        if (item.bg.equals("DEFAULT") && item.border.equals("DEFAULT") && (normal || !button)) {
            view.setBackground(control.defaultBackground);
            view.setBackgroundTintList(control.defaultBackgroundTint);
        } else {
            GradientDrawable background=new GradientDrawable();
            background.setCornerRadius(button?dp(4):0);
            background.setColor(AppTheme.color(item.bg,button?theme.button:Color.TRANSPARENT));
            if (!item.border.equals("DEFAULT") || (!normal && button))
                background.setStroke(dp(1),AppTheme.color(item.border,theme.border));
            view.setBackgroundTintList(null);
            if (button) {
                GradientDrawable mask=new GradientDrawable();
                mask.setColor(Color.WHITE); mask.setCornerRadius(dp(4));
                int ripple=theme==AppTheme.HIGH_CONTRAST?0x55000000:0x55ffffff;
                view.setBackground(new RippleDrawable(ColorStateList.valueOf(ripple),background,mask));
            } else view.setBackground(background);
        }
        // Background changes may change native padding.
        if (button) view.setPadding(dp(5),dp(4),dp(5),dp(4));
        else view.setPadding(dp(2),dp(1),dp(2),dp(1));
    }
    private int dp(int n) { return Math.round(n*context.getResources().getDisplayMetrics().density); }
    private static float size(String s) { return s.equals("SMALL")?12.8f:s.equals("LARGE")?20.8f:16f; }
    private static int horizontal(String s) {
        return s.equals("RIGHT")?Gravity.RIGHT:s.equals("CENTER")?Gravity.CENTER_HORIZONTAL:Gravity.LEFT;
    }
    private static int vertical(String s) {
        return s.equals("TOP")?Gravity.TOP:s.equals("BOTTOM")?Gravity.BOTTOM:Gravity.CENTER_VERTICAL;
    }

    // Natural cell minima are measured without a width constraint. The
    // HorizontalScrollView expands to those minima or the viewport, whichever is larger.
    private static final class WeightedRow extends ViewGroup {
        private final java.util.ArrayList<Double> weights=new java.util.ArrayList<>();
        private int[] widths;
        WeightedRow(Context context) { super(context); }
        void addCell(View cell,double weight) {
            weights.add(weight); addView(cell,new ViewGroup.LayoutParams(-2,-2));
        }
        @Override protected void onMeasure(int widthSpec,int heightSpec) {
            int n=getChildCount();
            int[] minimum=new int[n]; double[] w=new double[n];
            int naturalWidth=0,naturalHeight=0;
            int free=MeasureSpec.makeMeasureSpec(0,MeasureSpec.UNSPECIFIED);
            for (int i=0;i<n;++i) {
                View child=getChildAt(i);
                child.measure(free,free);
                minimum[i]=child.getMeasuredWidth();
                naturalWidth+=minimum[i]; naturalHeight=Math.max(naturalHeight,child.getMeasuredHeight());
                w[i]=weights.get(i);
            }
            int width=resolveSize(naturalWidth,widthSpec);
            int height=resolveSize(naturalHeight,heightSpec);
            widths=Allocation.split(Math.max(width,naturalWidth),minimum,w);
            for (int i=0;i<n;++i)
                getChildAt(i).measure(MeasureSpec.makeMeasureSpec(widths[i],MeasureSpec.EXACTLY),
                        MeasureSpec.makeMeasureSpec(height,MeasureSpec.EXACTLY));
            setMeasuredDimension(width,height);
        }
        @Override protected void onLayout(boolean changed,int l,int t,int r,int b) {
            int x=0;
            for (int i=0;i<getChildCount();++i) {
                View child=getChildAt(i);
                child.layout(x,0,x+widths[i],b-t);
                x+=widths[i];
            }
        }
    }
}
