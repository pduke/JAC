package app.QaR5SWZFLJ.jsonguiconsole;

import android.content.Context;
import android.view.View;
import android.view.ViewGroup;
import android.widget.ArrayAdapter;
import android.widget.LinearLayout;
import android.widget.TextView;

@SuppressWarnings("rawtypes")
public class JacAdapter extends ArrayAdapter {
    private Context context;
    private int textSize;
    private LinearLayout.LayoutParams lp;
    private int gravity;
    public JacAdapter(Context context, int textViewResourceId, int textSize, LinearLayout.LayoutParams lp, int gravity) {
        super(context, textViewResourceId);
        this.context=context;
        this.textSize=textSize;
        this.lp=lp;
        this.gravity=gravity;
    }
    public TextView getView(int position, View convertView, ViewGroup parent) {
        TextView v = (TextView) super.getView(position, convertView, parent);
        v.setTextAppearance(context, textSize);
        v.setLayoutParams(lp);
        v.setGravity(gravity);
        return v;
    }
    public TextView getDropDownView(int position, View convertView, ViewGroup parent) {
        TextView v = (TextView) super.getDropDownView(position, convertView, parent);
        v.setTextAppearance(context, textSize);
        v.setGravity(gravity);
        return v;
    }
}
