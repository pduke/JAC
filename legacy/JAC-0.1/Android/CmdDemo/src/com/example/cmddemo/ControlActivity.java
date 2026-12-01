package com.example.cmddemo;
import org.json.JSONException;
import org.json.JSONObject;

import android.app.Activity;
import android.content.Intent;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.Typeface;
import android.os.Bundle;
import android.text.InputFilter;
import android.text.InputType;
import android.util.Log;
import android.view.Gravity;
import android.view.View;
import android.view.WindowManager;
import android.view.View.OnClickListener;
import android.view.inputmethod.EditorInfo;
//import android.view.WindowManager.LayoutParams;
import android.widget.CompoundButton;
import android.widget.CompoundButton.OnCheckedChangeListener;
import android.widget.ProgressBar;
import android.widget.RadioButton;
import android.widget.RadioGroup;
import android.widget.ScrollView;
import android.widget.LinearLayout;
import android.widget.LinearLayout.LayoutParams;
import android.widget.Button;
import android.widget.SeekBar;
import android.widget.Switch;
import android.widget.TextView;
import android.widget.EditText;
import android.widget.CheckBox;
import android.widget.CheckedTextView;

public class ControlActivity  extends Activity {
	private static final String TAG = "ControlActivity";
    private static final boolean D = true;
	
    public static ControlActivity controlInstance;

    private ScrollView sv;
	private LinearLayout llv;
	private LinearLayout llh;
	private RadioGroup rg;
	
	private static final int PLAIN_TEXT 			= 1;
	private static final int INTEGER 				= 2;
	private static final int SIGNED_INTEGER 		= 3;
	private static final int DECIMAL 				= 4;
	private static final int SIGNED_DECIMAL 		= 5;
	private static final int PASSWORD 			= 6;
	
	private static final int GRAVITY_LEFT 		= Gravity.LEFT;
	private static final int GRAVITY_CENTER 		= Gravity.CENTER_HORIZONTAL;
	private static final int GRAVITY_RIGHT		= Gravity.RIGHT;
	
	private static final int STYLE_SMALL			= android.R.style.TextAppearance_Small;
	private static final int STYLE_MEDIUM			= android.R.style.TextAppearance_Medium;
	private static final int STYLE_LARGE			= android.R.style.TextAppearance_Large;
	
	private static final int LARGE_BAR			= android.R.attr.progressBarStyleLarge;
	private static final int SMALL_BAR			= android.R.attr.progressBarStyleSmall;
	private static final int HORIZONTAL_BAR		= android.R.attr.progressBarStyleHorizontal;
	
	private static final int LAYOUT_HORIZONTAL	= LinearLayout.HORIZONTAL;
	private static final int LAYOUT_VERTICAL		= LinearLayout.VERTICAL;

	private static final String EXE				= "EXE";
	private static final String BLANK				= "BLANK";
	private static final String ADDTEXT			= "ADDTEXT";
	private static final String ADDLINE			= "ADDLINE";
	private static final String ADDSPACE			= "ADDSPACE";
	private static final String ADDSWITCH			= "ADDSWITCH";
	
	private static final String GETSWITCHSTATE	= "GETSWITCHSTATE";
	private static final String SETSWITCHSTATE	= "SETSWITCHSTATE";

	private static final String ID				= "ID";
	private static final String TEXT				= "TEXT";
	private static final String GRAVITY			= "GRAVITY";
	private static final String WEIGHT			= "WEIGHT";
	private static final String SIZE				= "SIZE";
	private static final String HEIGHT			= "HEIGHT";
	private static final String SMALL				= "SMALL";
	private static final String MEDIUM			= "MEDIUM";
	private static final String LARGE				= "LARGE";
	private static final String LEFT				= "LEFT";
	private static final String CENTER			= "CENTER";
	private static final String RIGHT				= "RIGHT";

	private static final String STATE				= "STATE";
	private static final String ON				= "ON";
	private static final String OFF				= "OFF";

	
   public void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        controlInstance = this;
        setContentView(javaInitializeLayout(controlInstance));
   }

   private OnCheckedChangeListener ccListen = new OnCheckedChangeListener(){
		@Override
		public void onCheckedChanged(CompoundButton v, boolean isOn) {
   	        if(D) Log.i(TAG, "CanonicalName " + v.getClass().getCanonicalName().toString());
			jniCheckAction(v, isOn);
       }
   };
   
   public void jniCheckAction(CompoundButton v, boolean state){
	   	JSONObject callerMsg = new JSONObject();
	   	try {callerMsg.put("EXE", "ACTION");
			callerMsg.put("ID", Integer.toString(v.getId()));
			if(v.getClass().getCanonicalName().toString().equals("android.widget.Switch")){
				callerMsg.put("STATE", state ? "ON" : "OFF");
			}
	   	} catch (JSONException e) {
	   	}
	   	MainActivity.mService.write((callerMsg.toString()+"\n").getBytes());
   }
   
   
   public void javaProcessJSON(JSONObject jo) throws JSONException{
   		int gravity=0;
   		int size=0;
   		boolean state;
        if(D) Log.i(TAG, "processJSON ++");

        // blank screen
   		if(jo.getString(EXE).equals(BLANK)){
   			controlInstance.setContentView(javaInitializeLayout(controlInstance));
   		}
        
        // addText()
   		if(jo.getString(EXE).equals(ADDTEXT)){
   	        if(D) Log.i(TAG, "ADDTEXT");
   			if(jo.getString(SIZE).equals(SMALL)) size = STYLE_SMALL;
   			if(jo.getString(SIZE).equals(MEDIUM)) size = STYLE_MEDIUM;
   			if(jo.getString(SIZE).equals(LARGE)) size = STYLE_LARGE;
   			if(jo.getString(GRAVITY).equals(LEFT)) gravity = GRAVITY_LEFT;
   			if(jo.getString(GRAVITY).equals(CENTER)) gravity = GRAVITY_CENTER;
   			if(jo.getString(GRAVITY).equals(RIGHT)) gravity = GRAVITY_RIGHT;
	    	TextView tv = new TextView(controlInstance);
	    	LayoutParams lp = new LayoutParams(LayoutParams.WRAP_CONTENT, 
	   			LayoutParams.WRAP_CONTENT, Float.parseFloat(jo.getString(WEIGHT)));
	    	lp.gravity = Gravity.CENTER_VERTICAL;
	    	tv.setGravity(Gravity.CENTER_VERTICAL | gravity);
	    	tv.setLayoutParams(lp);
	    	tv.setTypeface(Typeface.MONOSPACE);
	    	tv.setTextAppearance(this, size);
	    	tv.setSingleLine();
	    	tv.setText(jo.getString(TEXT));
	    	llh.addView(tv);
   		}
   		
   		// addLine()
   		if(jo.getString(EXE).equals(ADDLINE)){
   	        if(D) Log.i(TAG, "ADDLINE");
	    	llh = new LinearLayout(controlInstance);
	        llh.setOrientation(LinearLayout.HORIZONTAL);
	    	LayoutParams lp = new LayoutParams(LayoutParams.MATCH_PARENT, Integer.parseInt(jo.getString(HEIGHT)));
	        llh.setLayoutParams(lp);
	        llh.setBackgroundColor(getResources().getColor(R.color.app_title));
	        llv.addView(llh);
	        nextLine();
   		}
   		
   		// addDividerSpace()
   		if(jo.getString(EXE).equals(ADDSPACE)){
   	        if(D) Log.i(TAG, "ADDSPACE");
   	        if(D) Log.i(TAG, "HEIGHT: " + jo.getString(HEIGHT));
	    	llh = new LinearLayout(controlInstance);
	        llh.setOrientation(LinearLayout.HORIZONTAL);
	    	LayoutParams lp = new LayoutParams(LayoutParams.MATCH_PARENT, Integer.parseInt(jo.getString(HEIGHT)));
	        llh.setLayoutParams(lp);
	        llv.addView(llh);
	        nextLine();
   		}
   		
   		// addSwitch()
   		if(jo.getString(EXE).equals(ADDSWITCH)){
   	        if(D) Log.i(TAG, "ADDSWITCH");
   			if(jo.getString(SIZE).equals(SMALL)) size = STYLE_SMALL;
   			if(jo.getString(SIZE).equals(MEDIUM)) size = STYLE_MEDIUM;
   			if(jo.getString(SIZE).equals(LARGE)) size = STYLE_LARGE;
   			if(jo.getString(GRAVITY).equals(LEFT)) gravity = GRAVITY_LEFT;
   			if(jo.getString(GRAVITY).equals(CENTER)) gravity = GRAVITY_CENTER;
   			if(jo.getString(GRAVITY).equals(RIGHT)) gravity = GRAVITY_RIGHT;
   			state = false;
   			if(jo.getString(STATE).equals(ON)) state = true;
			Switch s = new Switch(controlInstance);
	    	s.setId(Integer.parseInt(jo.getString(ID)));
	    	LayoutParams lp = new LayoutParams(LayoutParams.WRAP_CONTENT, 
	       			LayoutParams.WRAP_CONTENT, Float.parseFloat(jo.getString(WEIGHT)));
	       	lp.gravity = Gravity.CENTER_VERTICAL;
	       	s.setGravity(Gravity.CENTER_VERTICAL | gravity);
	    	s.setLayoutParams(lp);
	    	s.setTypeface(Typeface.MONOSPACE);
	    	s.setTextAppearance(this, size);
	    	s.setText(jo.getString(TEXT));
	    	s.setChecked(state);
	    	s.setOnCheckedChangeListener(ccListen);
	    	llh.addView(s);
   		}
   		
   		// getSwitch()
  		if(jo.getString(EXE).equals(GETSWITCHSTATE)){
   	        if(D) Log.i(TAG, "GETSWITCH");
   	        Switch s = (Switch) sv.findViewById(Integer.parseInt(jo.getString(ID)));
            JSONObject callerMsg = new JSONObject();
            try {
            	callerMsg.put("EXE", "ACTION");
            	callerMsg.put("ID", Integer.toString(s.getId()));
            	callerMsg.put("STATE", s.isChecked() ? "ON" : "OFF");
            } catch (JSONException e) {
            }
            MainActivity.mService.write((callerMsg.toString()+"\n").getBytes());
  		}
  		
   		// setSwitch()
  		if(jo.getString(EXE).equals(SETSWITCHSTATE)){
   	        if(D) Log.i(TAG, "SETSWITCH");
   	        Switch s = (Switch) sv.findViewById(Integer.parseInt(jo.getString(ID)));
   	        if(jo.getString(STATE).equals(ON)){
   	        	s.setChecked(true);
   	        }else{
   	        	s.setChecked(false);
   	        }
  		}
  		
        if(D) Log.i(TAG, "processJSON --");
   	}

    private ScrollView javaInitializeLayout(ControlActivity clazz){
    	sv = new ScrollView(clazz);
    	llv = new LinearLayout(clazz);
        llv.setOrientation(LinearLayout.VERTICAL);
    	LayoutParams lp = new LayoutParams(LayoutParams.MATCH_PARENT, 
       			LayoutParams.WRAP_CONTENT);
        llv.setLayoutParams(lp);
    	sv.addView(llv);
    	nextLine();
    	return(sv);
    }

   //------------------------------------------------------------------------------
   private void nextLine(){
    	llh = new LinearLayout(this);
        llh.setOrientation(LinearLayout.HORIZONTAL);
    	LayoutParams lp = new LayoutParams(LayoutParams.MATCH_PARENT, 
       			LayoutParams.WRAP_CONTENT);
        llh.setLayoutParams(lp);
    	llv.addView(llh);
    }


    //------------------------------------------------------------------------------

    private void addCheckBox(int id, String text, int gravity, float weight, int textSize){
		CheckBox c = new CheckBox(this);
    	c.setId(id);
    	LayoutParams lp = new LayoutParams(LayoutParams.WRAP_CONTENT, 
       			LayoutParams.WRAP_CONTENT, weight);
       	lp.gravity = Gravity.CENTER_VERTICAL;
       	c.setGravity(Gravity.CENTER_VERTICAL | gravity);
    	c.setLayoutParams(lp);
    	c.setTypeface(Typeface.MONOSPACE);
    	c.setTextAppearance(this, textSize);
    	c.setText(text);
    	llh.addView(c);
	}

	private void addButton(int id, String text, float weight, int textSize){
    	Button b = new Button(this);
    	b.setId(id);
    	LayoutParams lp = new LayoutParams(LayoutParams.WRAP_CONTENT, 
       			LayoutParams.WRAP_CONTENT, weight);
       	lp.gravity = Gravity.CENTER_VERTICAL;
       	b.setGravity(Gravity.CENTER);
    	b.setLayoutParams(lp);
    	b.setTypeface(Typeface.MONOSPACE);
    	b.setTextAppearance(this, textSize);
    	b.setText(text);
    	llh.addView(b);
	}

    private void addSeekBar(int id, int max, int gravity, float weight){
    	SeekBar s = new SeekBar(this);
    	s.setId(id);
    	LayoutParams lp = new LayoutParams(LayoutParams.WRAP_CONTENT, 
       			LayoutParams.WRAP_CONTENT, weight);
       	lp.gravity = Gravity.CENTER_VERTICAL | gravity;
       	s.setLayoutParams(lp);
    	s.setMax(max);
    	llh.addView(s);
	}

	private void addEditText(int id, String text, int length, int inputType, int gravity, float weight, int textSize){
    	EditText et = new EditText(this);
    	et.setId(id);
    	LayoutParams lp = new LayoutParams(LayoutParams.WRAP_CONTENT, 
       			LayoutParams.WRAP_CONTENT, weight);
       	lp.gravity = Gravity.CENTER_VERTICAL | gravity;
       	et.setGravity(gravity);
       	et.setLayoutParams(lp);
    	et.setImeOptions(EditorInfo.IME_FLAG_NO_EXTRACT_UI);
    	et.setSingleLine();
    	et.setFilters(new InputFilter[] { new InputFilter.LengthFilter(length) });
    	switch(inputType) {
    	case PLAIN_TEXT:
    		break;
    	case INTEGER:
    		et.setRawInputType(InputType.TYPE_CLASS_NUMBER);
    		break;
    	case SIGNED_INTEGER:
    		et.setRawInputType(InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_FLAG_SIGNED);
    		break;
    	case DECIMAL:
    		et.setRawInputType(InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_FLAG_DECIMAL);
    		break;
    	case SIGNED_DECIMAL:
    		et.setRawInputType(InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_FLAG_DECIMAL | InputType.TYPE_NUMBER_FLAG_SIGNED);
    		break;
    	case PASSWORD:
    		et.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_PASSWORD);
    		break;
    	}
     	et.setTextAppearance(this, textSize);
      	et.setTypeface(Typeface.MONOSPACE);
      	// setEms() is worthless so we measure and calc our own width
      	// using separate EditText so we don't screw up the main one
      	EditText tt = new EditText(this);
       	tt.setTypeface(Typeface.MONOSPACE);
    	tt.setTextAppearance(this, textSize);
        Paint textPaint = tt.getPaint();
        Rect bounds = new Rect();
        textPaint.getTextBounds("M",0,1,bounds);
       	et.setWidth(length * bounds.width());
    	et.setText(text);
    	llh.addView(et);
	}


    private void addRadioGroup(int orientation){
    	rg = new RadioGroup(this);
    	rg.setOrientation(orientation);
    	LayoutParams lp = new LayoutParams(LayoutParams.MATCH_PARENT, 
       			LayoutParams.WRAP_CONTENT);
    	rg.setLayoutParams(lp);
    	llh.addView(rg);
    }

    private void addRadioButton(int id, String text, int gravity, float weight, int textSize, boolean checked){
		RadioButton b = new RadioButton(this);
    	b.setId(id);
    	LayoutParams lp = new LayoutParams(LayoutParams.WRAP_CONTENT, 
       			LayoutParams.WRAP_CONTENT, weight);
       	lp.gravity = Gravity.CENTER_VERTICAL;
       	b.setGravity(Gravity.CENTER_VERTICAL | gravity);
    	b.setLayoutParams(lp);
    	b.setTypeface(Typeface.MONOSPACE);
    	b.setTextAppearance(this, textSize);
    	b.setChecked(checked);
    	b.setText(text);
    	rg.addView(b);
	}

    private void addProgressBar(int id, int max, int gravity, float weight, int attr, int width, int height){
    	ProgressBar p = new ProgressBar(this, null, attr);
    	p.setId(id);
    	LayoutParams lp = new LayoutParams(LayoutParams.WRAP_CONTENT, 
       			LayoutParams.WRAP_CONTENT, weight);
       	lp.gravity = Gravity.CENTER_VERTICAL | gravity;
       	p.setLayoutParams(lp);
    	p.setMax(max);
    	if((width > 0) && (height > 0)){
        	llh.addView(p, width, height);
    	} else {
        	llh.addView(p);
    	}
	}

}
/*
addDividerSpace(30);
addText(1, "microMAN Demo", GRAVITY_CENTER, 1.0f, STYLE_LARGE);
addDividerLine(1);
addProgressBar(40, 256, GRAVITY_CENTER, 1.0f, STYLE_SMALL_BAR, 50, 50);
addDividerLine(1);
addProgressBar(40, 256, GRAVITY_CENTER, 1.0f, STYLE_LARGE_BAR, 80, 80);
addDividerLine(1);
addProgressBar(40, 256, GRAVITY_CENTER, 1.0f, HORIZONTAL_BAR, 0, 0);
addDividerLine(1);
addRadioGroup(VERTICAL);
addRadioButton(33, "Pick Me", GRAVITY_LEFT, 1.0f, MEDIUM, true);
addRadioButton(34, "No, Pick Me", GRAVITY_LEFT, 0.0f, MEDIUM, false);
addDividerLine(1);




addText(40, "Enter Text", GRAVITY_LEFT, 0.0f, MEDIUM);
addEditText(50, "", 10, TEXT, GRAVITY_LEFT, 0.0f, STYLE_LARGE);
addDividerLine(1);

addText(2, "Select Test", GRAVITY_LEFT, 1.0f, MEDIUM);
addCheckBox(3, "", GRAVITY_RIGHT, 0.0f, STYLE_LARGE);
addDividerLine(1);
addText(4, "Select Test", GRAVITY_LEFT, 0.0f, MEDIUM);
addCheckBox(6, "", GRAVITY_LEFT, 0.5f, STYLE_LARGE);
addText(5, "Select Test", GRAVITY_LEFT, 0.0f, MEDIUM);
addCheckBox(7, "", GRAVITY_LEFT, 0.5f, STYLE_LARGE);
addDividerLine(1);
addText(10, "Test", GRAVITY_CENTER, 0.33f, MEDIUM);
addText(11, "Test", GRAVITY_CENTER, 0.33f, MEDIUM);
addText(12, "Test", GRAVITY_CENTER, 0.33f, MEDIUM);
addDividerLine(1);
addCheckBox(20, "Option 1", GRAVITY_LEFT, 1.0f, MEDIUM);
addDividerLine(1);
addCheckBox(21, "Option 2", GRAVITY_LEFT, 0.5f, MEDIUM);
addCheckBox(22, "Option 3", GRAVITY_LEFT, 0.5f, MEDIUM);
addDividerLine(1);
addButton(30, "Click", 1.0f, MEDIUM);
addDividerLine(1);
addButton(29, "Click", 0.0f, STYLE_SMALL);
addButton(29, "Click", 0.0f, MEDIUM);
addButton(29, "Click", 0.0f, STYLE_LARGE);
addDividerLine(1);
addButton(31, "Click", 0.33f, STYLE_SMALL);
addButton(32, "Click", 0.33f, MEDIUM);
addButton(33, "Click", 0.33f, STYLE_LARGE);
addDividerLine(1);
addSeekBar(40, 1024, GRAVITY_CENTER, 1.0f);
addDividerLine(1);
addSeekBar(41, 1024, GRAVITY_LEFT, 0.5f);
addSeekBar(42, 1024, GRAVITY_CENTER, 0.5f);
addDividerLine(1);
addText(2, "Select Test", GRAVITY_LEFT, 1.0f, MEDIUM);
addSwitch(3, "", GRAVITY_RIGHT, 0.0f, STYLE_LARGE);
addDividerLine(1);
addText(4, "Select Test", GRAVITY_LEFT, 0.0f, MEDIUM);
addSwitch(6, "", GRAVITY_LEFT, 0.5f, STYLE_LARGE);
addText(5, "Select Test", GRAVITY_LEFT, 0.0f, MEDIUM);
addSwitch(7, "", GRAVITY_LEFT, 0.5f, STYLE_LARGE);
addDividerLine(1);
addSwitch(7, "The Switch", GRAVITY_LEFT, 1.0f, STYLE_LARGE);
nextLine();
addSwitch(7, "The Switch", GRAVITY_CENTER, 1.0f, STYLE_LARGE);
nextLine();
addSwitch(7, "The Switch", GRAVITY_RIGHT, 1.0f, STYLE_LARGE);
nextLine();
addSwitch(20, "Option 1", GRAVITY_LEFT, 1.0f, MEDIUM);
addDividerLine(1);
addSwitch(21, "Option 2", GRAVITY_LEFT, 0.5f, MEDIUM);
addSwitch(22, "Option 3", GRAVITY_LEFT, 0.5f, MEDIUM);
addDividerLine(1);

TextView t = new TextView(this);
t.setTypeface(Typeface.MONOSPACE);
t.setTextAppearance(this, STYLE_LARGE);
Paint textPaint = t.getPaint();
Rect bounds = new Rect();
textPaint.getTextBounds("M",0,1,bounds);
int h = bounds.height();
int w = bounds.width();        
float wf = textPaint.measureText("M");        

addText(10, "h:"+h+" w:"+w+" wf:"+wf, GRAVITY_CENTER, 1.0f, MEDIUM);

JSONObject msg = new JSONObject();
try {
	msg.put("EXE", "SCREEN");
} catch (JSONException e) {
}
nextLine();
addText(10, msg.toString(), GRAVITY_CENTER, 1.0f, MEDIUM);

addHorizontalLinearLayout();

addEditText(11, "abc", 6, TEXT);
addEditText(12, "", 6, INTEGER);
addHorizontalLinearLayout();

addEditText(13, "", 6, SIGNED_INTEGER);
addHorizontalLinearLayout();
addEditText(14, "", 6, DECIMAL);
addEditText(15, "", 6, SIGNED_DECIMAL);
addHorizontalLinearLayout();
addEditText(16, "", 6, PASSWORD);
addButton(17, "click ME");
addHorizontalLinearLayout();
addSeekBar(18, 128);
*/
//for(int i = 0; i < 20; i++) {
//	addCheckBox(i+99, "click ME");
//}

