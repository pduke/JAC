package app.QaR5SWZFLJ.jsonguiconsole;
import java.util.Date;
import java.util.List;
import java.util.TimeZone;

import org.json.JSONException;  
import org.json.JSONObject;

import android.app.Activity;
import android.content.Context;
import android.graphics.Color;
//import android.content.pm.PackageManager;
//import android.content.pm.PackageManager.NameNotFoundException;
//import android.content.pm.Signature;
import android.graphics.Paint;
import android.graphics.Paint.Align;
import android.graphics.Rect;
import android.graphics.Typeface;
import android.os.Bundle;
import android.text.InputFilter;
import android.text.InputType;
import android.text.format.DateFormat;
import android.util.Log;
import android.view.Gravity;
import android.view.View; 
import android.view.View.OnClickListener;
import android.view.ViewGroup;
import android.view.inputmethod.EditorInfo;
import android.widget.AdapterView;
import android.widget.AdapterView.OnItemSelectedListener;
import android.widget.ArrayAdapter;
import android.widget.CompoundButton;
import android.widget.CompoundButton.OnCheckedChangeListener;
import android.widget.LinearLayout;
import android.widget.SeekBar;
import android.widget.SeekBar.OnSeekBarChangeListener;
import android.widget.EditText; 
import android.widget.Spinner;
import android.widget.TextView;
import android.widget.Toast;

public class ControlActivity  extends Activity {
	private static final String TAG = "ControlActivity";
    private static boolean D = true;
	
    public static ControlActivity controlInstance; 

	public native void libInitialize(); 
	public native void libProcessJSON(String json); 
	public native void libCheckAction(CompoundButton v, boolean state, String name);
	public native void libClickAction(View v, String name);
	public native void libChangeAction(SeekBar arg0, int arg1, boolean arg2, String name);
	public native void libItemSelected(int position, long id);
	
	public native void addView(View v);  

	
	static {
		System.loadLibrary("jsonGUI"); 
	} 
	
	@Override 
	public void onCreate(Bundle savedInstanceState) {
		super.onCreate(savedInstanceState);
		controlInstance = this;
		D = MainActivity.D;
		libInitialize();
	}
   
   private OnCheckedChangeListener ccListen = new OnCheckedChangeListener(){
		@Override
		public void onCheckedChanged(CompoundButton v, boolean isOn) {
   	        libCheckAction(v, isOn, v.getClass().getCanonicalName().toString());
       }
   };
      
   private OnClickListener cListen = new OnClickListener() {
		@Override
	    public void onClick(View v) {
   	        libClickAction(v, v.getClass().getCanonicalName().toString());
	    }
   };
   
   private OnSeekBarChangeListener sListen = new OnSeekBarChangeListener() {
		@Override
		public void onProgressChanged(SeekBar arg0, int arg1, boolean arg2) {
   	        libChangeAction(arg0, arg1, arg2, arg0.getClass().getCanonicalName().toString());
		}
		@Override
		public void onStartTrackingTouch(SeekBar arg0) {
		}
		@Override
		public void onStopTrackingTouch(SeekBar arg0) {
		}
   };
   
   private OnItemSelectedListener iListen = new OnItemSelectedListener() {
		@Override
		public void onItemSelected(AdapterView<?> parent, View view, int position, long id){
            if(D) Log.i(TAG, "iListen " + position + " " + parent.getId());
			libItemSelected(position, parent.getId());
		}
		@Override
		public void onNothingSelected(AdapterView<?> arg0) {
		}
   };
   
   public int getLineColor(){
//	   return getResources().getColor(R.color.app_title);
	   return getResources().getColor(android.R.color.holo_blue_bright);
   }
   
   public void setCCL(CompoundButton jObj){
	   jObj.setOnCheckedChangeListener(ccListen);
   }
   
   public void setCL(CompoundButton jObj){
	   jObj.setOnClickListener(cListen);
   }
   
   public void setSL(SeekBar jObj){
	   jObj.setOnSeekBarChangeListener(sListen);
   }
   
   public void sendMsg(String js){
       MainActivity.mService.write((js+"\n").getBytes());
   }
   
   
   @SuppressWarnings("unchecked")
   public void javaProcessJSON(String js) throws JSONException{
        if(D) Log.i(TAG, "processJSON ++");
        JSONObject jObj = null;
//        js = js.replace("/", "//");
        if(D) Log.i(TAG, js);
        
        try {
            jObj = new JSONObject(js);
        } catch (JSONException e) {
            Log.e(TAG, "Error parsing data " + e.toString());
            return;
        }

        if(jObj.getString("EXE").equals("ADDSPINNER")){
            if(D) Log.i(TAG, "ADDSPINNER");
            Spinner spinner = new Spinner(this, Spinner.MODE_DROPDOWN);
            spinner.setId(Integer.parseInt(jObj.getString("ID")));
            
            int text_appearance = android.R.style.TextAppearance_Small;
            if(jObj.getString("SIZE").equals("MEDIUM")){
                text_appearance = android.R.style.TextAppearance_Medium;
            }
            if(jObj.getString("SIZE").equals("LARGE")){
                text_appearance = android.R.style.TextAppearance_Large;
            }
            
            int gravity = Gravity.LEFT; 
            if(jObj.getString("GRAVITY").equals("CENTER")){
            	gravity = Gravity.CENTER;
            }
            if(jObj.getString("GRAVITY").equals("RIGHT")){
            	gravity = Gravity.RIGHT;
            }

            float weight = Float.parseFloat(jObj.getString("WEIGHT"));

            LinearLayout.LayoutParams lp = new  LinearLayout.LayoutParams(
            		LinearLayout.LayoutParams.WRAP_CONTENT,
            		LinearLayout.LayoutParams.WRAP_CONTENT,
            		weight);

            JacAdapter ja = new JacAdapter( 
    				this,
    				android.R.layout.simple_spinner_item,
    				text_appearance,
    				lp,
    				gravity);

    		spinner.setAdapter(ja);
            spinner.setLayoutParams(lp);
            spinner.setGravity(gravity);
            spinner.setOnItemSelectedListener(iListen);
            addView(spinner);
        	return;
        }
        
        if(jObj.getString("EXE").equals("ADDSPINNERTEXT")){
            if(D) Log.i(TAG, "ADDSPINNERTEXT");
        	Spinner spinner = (Spinner) findViewById(Integer.parseInt(jObj.getString("ID")));
        	JacAdapter ja = (JacAdapter) spinner.getAdapter();
        	ja.add(jObj.getString("TEXT"));
        	return;
        }

        if(jObj.getString("EXE").equals("SELECTSPINNERINDEX")){
            if(D) Log.i(TAG, "SELECTSPINNERINDEX " + Integer.parseInt(jObj.getString("ID")) + " " + Integer.parseInt(jObj.getString("INDEX")));
        	Spinner spinner = (Spinner) findViewById(Integer.parseInt(jObj.getString("ID")));
        	spinner.setSelection(Integer.parseInt(jObj.getString("INDEX")));        	
        	return;
        }
        
        if(jObj.getString("EXE").equals("SPINNERGETTIMEZONES")){
            if(D) Log.i(TAG, "SPINNERGETTIMEZONES");
	        String[] tzIDs = TimeZone.getAvailableIDs();
	        Spinner spinner = (Spinner) findViewById(Integer.parseInt(jObj.getString("ID")));
        	JacAdapter ja = (JacAdapter) spinner.getAdapter();
	        for (int i = 0; i < tzIDs.length; i++) {
	        	ja.add(tzIDs[i]);
	        }
        	return;
        }
        
        if(jObj.getString("EXE").equals("SELECTSPINNERTEXT")){
            if(D) Log.i(TAG, "SELECTSPINNERTEXT");
        	Spinner spinner = (Spinner) findViewById(Integer.parseInt(jObj.getString("ID")));
        	JacAdapter ja = (JacAdapter) spinner.getAdapter();
        	spinner.setSelection(ja.getPosition(jObj.getString("TEXT")));        	
        	return;
        }
        
        if(jObj.getString("EXE").equals("SPINNERGETTEXT")){
            if(D) Log.i(TAG, "SPINNERGETTEXT");
        	Spinner spinner = (Spinner) findViewById(Integer.parseInt(jObj.getString("ID")));
        	String text = spinner.getSelectedItem().toString();
        	JSONObject jo = new JSONObject();
        	jo.put("EXE", "SPINNERGETTEXT");
        	jo.put("TEXT", text); 
        	sendMsg(jo.toString());
        	return; 
        }
        
        libProcessJSON(js);
   	}

   public void setBoxWidth(EditText eB, int cL){ 
		eB.setImeOptions(EditorInfo.IME_FLAG_NO_EXTRACT_UI);
		eB.setFilters(new InputFilter[] { new InputFilter.LengthFilter(cL) });
		Paint p = new Paint();
		Rect rB = new Rect();
		p.setTextAlign(Align.LEFT);
		p.setTextSize(eB.getTextSize());
		p.setTypeface(Typeface.MONOSPACE);
//		p.setTypeface(eB.getTypeface());
		String s = new String(new char[cL]).replace('\0', 'M');
		p.getTextBounds(s,0,cL,rB);
		int iP = eB.getPaddingRight();
		eB.setPadding(iP, eB.getPaddingTop(), iP, eB.getPaddingBottom());
		eB.setWidth(rB.width() + (2*iP)); 
   }
   
   public void setInputType(EditText editBox, String inputType){
		if(inputType.equalsIgnoreCase("INTEGER"))
			editBox.setRawInputType(InputType.TYPE_CLASS_NUMBER);
		if(inputType.equalsIgnoreCase("SIGNED_INTEGER"))
			editBox.setRawInputType(InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_FLAG_SIGNED);
		if(inputType.equalsIgnoreCase("DECIMAL"))
			editBox.setRawInputType(InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_FLAG_DECIMAL);
		if(inputType.equalsIgnoreCase("SIGNED_DECIMAL"))
			editBox.setRawInputType(InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_FLAG_DECIMAL | InputType.TYPE_NUMBER_FLAG_SIGNED);
		if(inputType.equalsIgnoreCase("PASSWORD"))
	   		editBox.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_PASSWORD);
   }
   
   public void displayMessage(String msg){
       Toast.makeText(getApplicationContext(), msg, Toast.LENGTH_SHORT).show();
   }
   
   public void logMessage(String msg){
       CmdActivity.addToList(msg + "\n");
   }
   
   public String getDateTime(){
	   Date now = new java.util.Date();
	   String date = DateFormat.format("yyyy-MM-dd", now).toString();
	   String strDay = DateFormat.format("E", now).toString();
	   String time = DateFormat.format("kk:mm:ss", now).toString();
	   String[] days = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
	   int day=0;
	   for(int i=0; i<days.length; i++){
		   if(days[i].equals(strDay)){
			   day=i+1;
			   break;
		   }
	   }
	   return(date+","+String.format("%01d", day)+","+time);
   }
}
