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
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.util.HashMap;
import java.util.Map;

public final class ScreenRenderer {
    public interface PressHandler { void press(String id,long token); }
    private final LinearLayout page;
    private final Context context;
    private final PressHandler handler;
    private final Map<Long, Control> controls=new HashMap<>();
    private long layout=-1;
    private static final class Control {
        final TextView view;
        final Drawable defaultBackground;
        final ColorStateList defaultText;
        ScreenModel.Item item;
        Control(TextView view) {
            this.view=view; defaultBackground=view.getBackground(); defaultText=view.getTextColors();
        }
    }

    public ScreenRenderer(LinearLayout page, PressHandler handler) {
        this.page=page; context=page.getContext(); this.handler=handler;
    }
    public void clear() {
        page.removeAllViews(); controls.clear(); layout=-1;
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
                TextView text=button?new Button(context):new TextView(context);
                text.setSingleLine(true);
                text.setEllipsize(null);
                text.setTextSize(size(item.size));
                if (button) {
                    Button b=(Button)text;
                    b.setAllCaps(false); b.setMinWidth(0); b.setMinimumWidth(dp(48));
                    b.setMinHeight(0); b.setMinimumHeight(dp(46));
                    b.setPadding(dp(5),dp(4),dp(5),dp(4));
                    b.setOnClickListener(v->handler.press(item.id,item.token));
                } else {
                    text.setPadding(dp(2),dp(1),dp(2),dp(1));
                    text.setGravity(Gravity.CENTER_VERTICAL|horizontal(item.gravity));
                    text.setTextColor(Color.BLACK);
                }
                boolean fillWidth=!button || (item.weight>0&&!item.explicitGravity);
                int gravity=(button?horizontal(item.explicitGravity?item.gravity:"CENTER"):Gravity.LEFT)
                        |vertical(item.valign);
                if (button) text.setGravity(Gravity.CENTER);
                FrameLayout.LayoutParams controlParams=new FrameLayout.LayoutParams(fillWidth?-1:-2,
                        "FILL".equals(item.valign)?-1:-2,gravity);
                // One dp per side stays inside the weighted slot: two adjacent
                // buttons have a 2 dp visible gap, without changing protocol weights.
                if (button) controlParams.setMargins(dp(1),dp(1),dp(1),dp(1));
                cell.addView(text,controlParams);
                Control control=new Control(text);
                controls.put(item.token,control);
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
            divider.setBackgroundColor(Color.DKGRAY);
            area.addView(divider,new FrameLayout.LayoutParams(-1,named?dp(1):h,Gravity.CENTER_VERTICAL));
        }
        page.addView(area,new LinearLayout.LayoutParams(-1,h));
    }

    private void apply(Control control,ScreenModel.Item item) {
        ScreenModel.Item previous=control.item;
        TextView view=control.view;
        if (previous==null || !previous.text.equals(item.text)) view.setText(item.text);
        if (previous==null || !previous.fg.equals(item.fg))
            view.setTextColor(item.fg.equals("DEFAULT")?control.defaultText:ColorStateList.valueOf(rgb(item.fg)));
        if (previous==null || !previous.bg.equals(item.bg) || !previous.border.equals(item.border)) {
            if (item.bg.equals("DEFAULT")&&item.border.equals("DEFAULT")) {
                view.setBackground(control.defaultBackground);
            } else {
                GradientDrawable background=new GradientDrawable();
                boolean button=item.kind==ScreenModel.Kind.BUTTON;
                background.setCornerRadius(button?dp(4):0);
                background.setColor(item.bg.equals("DEFAULT")?(button?0xffe0e0e0:Color.TRANSPARENT):rgb(item.bg));
                if (!item.border.equals("DEFAULT")) background.setStroke(dp(1),rgb(item.border));
                if (button) {
                    GradientDrawable mask=new GradientDrawable();
                    mask.setColor(Color.WHITE); mask.setCornerRadius(dp(4));
                    view.setBackground(new RippleDrawable(ColorStateList.valueOf(0x55ffffff),background,mask));
                } else view.setBackground(background);
            }
            // Background changes may change native padding.
            if (item.kind==ScreenModel.Kind.BUTTON) view.setPadding(dp(5),dp(4),dp(5),dp(4));
            else view.setPadding(dp(2),dp(1),dp(2),dp(1));
        }
        control.item=item;
    }
    private int dp(int n) { return Math.round(n*context.getResources().getDisplayMetrics().density); }
    private static float size(String s) { return s.equals("SMALL")?12.8f:s.equals("LARGE")?20.8f:16f; }
    private static int rgb(String s) { return Color.parseColor("#"+s); }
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
