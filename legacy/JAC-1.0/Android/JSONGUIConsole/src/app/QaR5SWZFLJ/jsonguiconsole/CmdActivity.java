package app.QaR5SWZFLJ.jsonguiconsole;

import android.app.Activity; 
import android.content.Context;
import android.content.Intent;
import android.os.Bundle;
import android.widget.Button;
import android.widget.TextView;
import android.view.View;
import android.view.View.OnClickListener;

public class CmdActivity  extends Activity {
	
	public static TextView textViewJson;
	public static Button btnShare, btnClear;
	Context me;

    @Override
	public void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.cmd_layout);
        textViewJson = (TextView) findViewById(R.id.jsonList);
        btnShare = (Button) findViewById(R.id.jsonShare);
        btnClear = (Button) findViewById(R.id.jsonClear);
        me = this;
        
    	// handle share/send button click
        btnShare.setOnClickListener (new OnClickListener(){
    		@Override
    		public void onClick(View v) {
    			Intent share = new Intent(Intent.ACTION_SEND); 
    			share.setType("text/plain");
    			share.putExtra(Intent.EXTRA_SUBJECT, "JSON LOG");
    			share.putExtra(Intent.EXTRA_TEXT, textViewJson.getText().toString());
    			startActivity(Intent.createChooser(share, "Share JSON"));    		}
    	});

    	// handle clear button click
        btnClear.setOnClickListener (new OnClickListener(){
    		@Override
    		public void onClick(View v) {
    			textViewJson.setText("");
    	        
    		}
    	});
    	
    }

    public static void addToList(String message){
    	if(ConfigActivity.chkLogJSON.isChecked()){
    		textViewJson.append(message);
        }
    }
    
}
