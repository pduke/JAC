package com.example.cmddemo;
import android.app.Activity;
import android.bluetooth.BluetoothDevice;
import android.content.Intent;
import android.content.SharedPreferences;
import android.os.Bundle;
import android.util.Log;
import android.view.View;
import android.view.View.OnClickListener;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.CompoundButton;
import android.widget.TextView;
import android.widget.Toast;

public class ConfigActivity  extends Activity { 
	private static final String TAG = "ConfigActivity";
    private static final boolean D = true;

    public static CheckBox chkStartupConnect, chkLogJSON;
	public static Button btnConnect, btnOtherDevice;
	public static TextView txtName, txtAddress;
	
    // Intent request codes
    public static final int REQUEST_CONNECT_DEVICE = 1;

	@Override
    public void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        if(D) Log.e(TAG, "++ ON CREATE ++");
        setContentView(R.layout.config_layout);
 
        txtName = (TextView) findViewById(R.id.textviewDeviceName);
        txtAddress = (TextView) findViewById(R.id.textviewMacAddress);
        chkStartupConnect = (CheckBox) findViewById(R.id.checkboxStartupConnect);
        chkLogJSON = (CheckBox) findViewById(R.id.checkboxLogJSON);
        btnConnect = (Button) findViewById(R.id.buttonConnect);
        btnOtherDevice = (Button) findViewById(R.id.buttonOther);
        
        // handle change in JSON display
        chkLogJSON.setOnCheckedChangeListener(new CompoundButton.OnCheckedChangeListener(){
			@Override
			public void onCheckedChanged(CompoundButton buttonView, boolean isChecked) {
				// setup tabs
		        if(D) Log.e(TAG, "onCheckedChanged chkLogJSON");
		        if(isChecked){
			        MainActivity.tabHost.getTabWidget().getChildAt(MainActivity.TAB_JSON).setVisibility(View.VISIBLE);
//			        MainActivity.bTabJSON = true;
		        }else{
			        MainActivity.tabHost.getTabWidget().getChildAt(MainActivity.TAB_JSON).setVisibility(View.GONE);
//			        MainActivity.bTabJSON = false;
		        }
			}
        });


        
        // handle connect button click
    	btnConnect.setOnClickListener (new OnClickListener(){
			@Override
			public void onClick(View v) {
				if(BluetoothService.mState == BluetoothService.STATE_NONE){
	                // connect to device
					String addr = txtAddress.getText().toString();
	                if(addr != null){
	                	MainActivity.connectDevice(addr);
	                }
				} else {
					// disconnect from device
					MainActivity.disconnect();
				}
			}
    	});
	
    	// handle scan button click
    	btnOtherDevice.setOnClickListener (new OnClickListener(){
			@Override
			public void onClick(View v) {
				// show bound bluetooth device dialog
	            // Launch the DeviceListActivity to see devices and do scan
		        Intent serverIntent = new Intent(v.getContext(), DeviceListActivity.class);
	            startActivityForResult(serverIntent, REQUEST_CONNECT_DEVICE);
			}
    	});
    	
        if(D) Log.e(TAG, "++ ON CREATExx ++");
	}

    public void onActivityResult(int requestCode, int resultCode, Intent data) {
        if(D) Log.d(TAG, "onActivityResult " + resultCode);
        switch (requestCode) {
        case REQUEST_CONNECT_DEVICE:
            // When DeviceListActivity returns with a device to connect
            if (resultCode == Activity.RESULT_OK) {
            	txtName.setText(data.getStringExtra(DeviceListActivity.EXTRA_DEVICE_NAME));
            	txtAddress.setText(data.getStringExtra(DeviceListActivity.EXTRA_DEVICE_ADDRESS));
                MainActivity.connectDevice(txtAddress.getText().toString());
//                Toast.makeText(this, "REQUEST_CONNECT_DEVICE - OK", Toast.LENGTH_LONG).show();
            }
            break;
        }
    }

}
