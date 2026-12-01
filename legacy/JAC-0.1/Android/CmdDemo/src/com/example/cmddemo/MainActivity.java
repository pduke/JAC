package com.example.cmddemo;

import java.io.DataInputStream;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.OutputStreamWriter;

import org.json.JSONException;
import org.json.JSONObject;

import android.os.Bundle;
import android.os.Handler;
import android.os.Message;
import android.app.ActionBar;
import android.app.Activity;
import android.util.Log;
import android.view.LayoutInflater;
import android.view.Menu;
import android.view.MenuInflater;
import android.view.View;
import android.view.Window;
import android.view.View.OnClickListener;
import android.app.TabActivity;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.content.Intent;
import android.content.SharedPreferences;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.ImageView;
import android.widget.ListView;
import android.widget.TabHost;
import android.widget.RelativeLayout;
import android.widget.TabWidget;
import android.widget.TextView;
import android.widget.Toast;
import android.widget.TabHost.TabSpec;

//public class MainActivity extends Activity {
public class MainActivity extends TabActivity {
	private static final String TAG = "CmdDemo";
    private static final boolean D = true;
    
    // Message types sent from the BluetoothChatService Handler
    public static final int MESSAGE_STATE_CHANGE = 1;
    public static final int MESSAGE_READ = 2;
    public static final int MESSAGE_WRITE = 3;
    public static final int MESSAGE_DEVICE_NAME = 4;
    public static final int MESSAGE_TOAST = 5;

    // Key names received from the BluetoothChatService Handler
    public static final String DEVICE_NAME = "device_name";
    public static final String TOAST = "toast";
	
    // Intent request codes
    private static final int REQUEST_ENABLE_BT = 2;

    // Name of the connected device
    public static String mConnectedDeviceName = null;
    // String buffer for outgoing messages
    public static StringBuffer mOutStringBuffer;
    // Local Bluetooth adapter
    public static BluetoothAdapter mBluetoothAdapter = null;
    // Member object for the chat services
    public static BluetoothService mService = null;

	public static TabHost tabHost;

    public static int TAB_AVR;
    public static int TAB_JSON;
    public static int TAB_CONFIG;
    
    public static MainActivity mActivity;
    
    public static final String PREFS_NAME = "PreferencesFile";
    
    public static StringBuilder msgBuffer = new StringBuilder();
    public static int openBraceCount = 0;
    
    
	@Override
	public void onCreate(Bundle savedInstanceState) {
	    
		super.onCreate(savedInstanceState);
        if(D) Log.e(TAG, "+++ ON CREATE +++");

        mActivity = this;
        
//        requestWindowFeature(Window.FEATURE_LEFT_ICON);
        setContentView(R.layout.activity_main);
//        setFeatureDrawableResource(Window.FEATURE_LEFT_ICON, R.drawable.avr_chip);
        
       // Get local Bluetooth adapter
        mBluetoothAdapter = BluetoothAdapter.getDefaultAdapter();

        // If the adapter is null, then Bluetooth is not supported
        if (mBluetoothAdapter == null) {
            Toast.makeText(this, "Bluetooth is not available", Toast.LENGTH_LONG).show();
            finish();
            return;
        }

        // If BT is not on, request that it be enabled.
        // setupChat() will then be called during onActivityResult
        if (!mBluetoothAdapter.isEnabled()) {
            Intent enableIntent = new Intent(BluetoothAdapter.ACTION_REQUEST_ENABLE);
            startActivityForResult(enableIntent, REQUEST_ENABLE_BT);
        // Otherwise, setup the chat session
        } else {
            setupDemo();
        }

}
    protected void onDestroy(){
        if(D) Log.e(TAG, "+++ ON DESTROY +++");
        super.onDestroy();
        
        // stop connections
        disconnect();
    }
 
    protected void onPause(){
        if(D) Log.e(TAG, "+++ ON PAUSE +++");
        super.onPause();
        savePrefs();
    }
 
    public void savePrefs(){
        if(D) Log.e(TAG, "savePrefs()");
        // We need an Editor object to make preference changes.
        // All objects are from android.context.Context
        SharedPreferences settings = getSharedPreferences(PREFS_NAME, 0);
        SharedPreferences.Editor editor = settings.edit();
        
        // Save preferences
        editor.putString("txtName", ConfigActivity.txtName.getText().toString());
        editor.putString("txtAddress", ConfigActivity.txtAddress.getText().toString());
        editor.putBoolean("chkStartupConnect", ConfigActivity.chkStartupConnect.isChecked());
        editor.putBoolean("chkLogJSON", ConfigActivity.chkLogJSON.isChecked());
        // Commit the edits!
        editor.commit();
        
        try {
            FileOutputStream fOut = openFileOutput("Json.Log", MODE_PRIVATE);
            OutputStreamWriter osw = new OutputStreamWriter(fOut);
            osw.write(CmdActivity.textViewJson.getText().toString());
            osw.flush();
            osw.close();
        } catch (IOException ioe) {
            Toast.makeText(this, "Error writing Json.log", Toast.LENGTH_SHORT).show();
        }

    }
    
    protected void onResume(){
        if(D) Log.e(TAG, "+++ ON RESUME +++");
        super.onResume();   	
    }
 
    @Override
    protected void onStop(){
       if(D) Log.e(TAG, "+++ ON STOP +++");
       super.onStop();

    }

    public static void disconnect(){
        // stop connections
        mService.stop();
    }
    
    @Override
    public void onStart() {
        super.onStart();
        if(D) Log.e(TAG, "++ ON START ++");
    }

    private void setupDemo() {
        Log.d(TAG, "setupDemo()");

        // setup tab content and activities
        setTabs();
        
		// Restore preferences
		SharedPreferences settings = getSharedPreferences(PREFS_NAME, 0);
		ConfigActivity.txtName.setText(settings.getString("txtName", ""));
		ConfigActivity.txtAddress.setText(settings.getString("txtAddress", ""));
		ConfigActivity.chkStartupConnect.setChecked(settings.getBoolean("chkStartupConnect", false));
		ConfigActivity.chkLogJSON.setChecked(settings.getBoolean("chkLogJSON", false));

        try {
        	FileInputStream fIn = openFileInput("Json.Log");
            DataInputStream dataIO = new DataInputStream(fIn);
            String strLine = null;
            while ((strLine = dataIO.readLine()) != null) {
            	CmdActivity.textViewJson.append(strLine+"\n");
            }
            dataIO.close();
            fIn.close();
        }
        catch  (Exception e) {  
        }
        
        
        if(!settings.getBoolean("chkLogJSON", false)){
	        tabHost.getTabWidget().getChildAt(MainActivity.TAB_JSON).setVisibility(View.GONE);
        }
        
        // hide control until connected
        tabHost.getTabWidget().getChildAt(MainActivity.TAB_AVR).setVisibility(View.GONE);

        // Initialize the BluetoothChatService to perform bluetooth connections
		mService = new BluetoothService(this, mHandler);

        // Initialize the buffer for outgoing messages
        mOutStringBuffer = new StringBuffer("");

        final ActionBar actionBar = getActionBar();

        // initialize title status
        setStatus(R.string.title_not_connected);
        
        // start connection?
        if(ConfigActivity.chkStartupConnect.isChecked()){
        	connectDevice(ConfigActivity.txtAddress.getText().toString());
        }
    }

    
    public void setTabs() {
		tabHost = getTabHost();
        if(D) Log.e(TAG, "setTabs()");
		tabHost.clearAllTabs();
		addTab(R.string.tab_1, R.drawable.control_tab, ControlActivity.class);	
		addTab(R.string.tab_2, R.drawable.cmd_tab, CmdActivity.class);
		addTab(R.string.tab_3, R.drawable.config_tab, ConfigActivity.class);
        // start tab activities
		tabHost.setCurrentTab(0);
        tabHost.setCurrentTab(1);
        tabHost.setCurrentTab(2);
        // assign tab index
        TAB_AVR = 0;
        TAB_JSON = 1;
        TAB_CONFIG = 2;
    }
	
	private void addTab(int labelId, int drawableId, Class<?> cls) {
        
		Intent intent = new Intent(this, cls);
		TabHost.TabSpec spec = tabHost.newTabSpec("tab" + labelId);		
		
		View tabIndicator = LayoutInflater.from(this).inflate(R.layout.tab_indicator, getTabWidget(), false);
		
		TextView title = (TextView) tabIndicator.findViewById(R.id.title);
		title.setText(labelId);
		ImageView icon = (ImageView) tabIndicator.findViewById(R.id.icon);
		icon.setImageResource(drawableId);
		
		spec.setIndicator(tabIndicator);
		spec.setContent(intent);
		tabHost.addTab(spec);
		
	}

    /**
     * Sends a message.
     * @param message  A string of text to send.
     */
    private void sendMessage(String message) {
        // Check that we're actually connected before trying anything
        if (mService.getState() != BluetoothService.STATE_CONNECTED) {
            Toast.makeText(this, R.string.not_connected, Toast.LENGTH_SHORT).show();
            return;
        }
 
        // Check that there's actually something to send
        if (message.length() > 0) {
            // Get the message bytes and tell the BluetoothChatService to write
            byte[] send = message.getBytes();
            mService.write(send);

            // Reset out string buffer to zero and clear the edit text field
            mOutStringBuffer.setLength(0);
        }
    }

    private final void setStatus(int resId) {
        final ActionBar actionBar = getActionBar();
        actionBar.setSubtitle(resId);
    }

    private final void setStatus(CharSequence subTitle) {
        final ActionBar actionBar = getActionBar();
        actionBar.setSubtitle(subTitle);
    }

    // The Handler that gets information back from the BluetoothChatService 
    private final Handler mHandler = new Handler() {
        @Override
        public void handleMessage(Message msg) {
            switch (msg.what) {
            case MESSAGE_STATE_CHANGE:
                if(D) Log.i(TAG, "MESSAGE_STATE_CHANGE: " + msg.arg1);
                switch (msg.arg1) {
                case BluetoothService.STATE_CONNECTED:
                    tabHost.getTabWidget().getChildAt(MainActivity.TAB_AVR).setVisibility(View.VISIBLE);
                	ConfigActivity.btnConnect.setEnabled(true);
                	ConfigActivity.btnConnect.setText(R.string.title_button_disconnect);
                	ConfigActivity.btnOtherDevice.setEnabled(false);
                    setStatus(getString(R.string.title_connected_to, mConnectedDeviceName));
                    // switch to control tab
                    tabHost.setCurrentTab(TAB_AVR);
                    // request app screen from device
                    JSONObject clientMsg = new JSONObject();
                    try {
//						Thread.sleep(10);
                    	clientMsg.put("EXE", "SCREEN");
//					} catch (InterruptedException e1) {
					} catch (JSONException e) {
					}
                    mService.write((clientMsg.toString()+"\n").getBytes());
                    CmdActivity.addToList("<connected> " + mConnectedDeviceName + "\n");
                    break;
                case BluetoothService.STATE_CONNECTING:
                	ConfigActivity.btnConnect.setEnabled(false);
                	ConfigActivity.btnConnect.setText(R.string.title_button_connecting);
                	ConfigActivity.btnOtherDevice.setEnabled(false);
                    setStatus(R.string.title_connecting);
                    break;
                case BluetoothService.STATE_NONE:
                    tabHost.getTabWidget().getChildAt(MainActivity.TAB_AVR).setVisibility(View.GONE);
                	ConfigActivity.btnConnect.setEnabled(true);
                	ConfigActivity.btnConnect.setText(R.string.title_button_connect);
                	ConfigActivity.btnOtherDevice.setEnabled(true);
                    setStatus(R.string.title_not_connected);
                    tabHost.setCurrentTab(TAB_CONFIG);
                    CmdActivity.addToList("<disconnected>\n");
                    break;
                }
                break;
            case MESSAGE_WRITE:
                byte[] writeBuf = (byte[]) msg.obj;
                // construct a string from the buffer
                String writeMessage = new String(writeBuf);
                CmdActivity.addToList("-->" + writeMessage);
                break;
            case MESSAGE_READ:
                if(D) Log.i(TAG, "MESSAGE_READ: ");
                byte[] readBuf = (byte[]) msg.obj;
                int len = msg.arg1;
                // construct a string from the valid bytes in the buffer
                String readMessage = new String(readBuf, 0, len);
                CmdActivity.addToList(readMessage);
                msgBuffer.append(readMessage);
//                if(D) Log.i(TAG, "msgBuffer: " + msgBuffer);
                int lineEnd = msgBuffer.indexOf("\n");
                while(lineEnd > 0){
                	try {
                        if(D) Log.i(TAG, "JSON: " + msgBuffer.substring(0, lineEnd));
                		JSONObject jo = new JSONObject(msgBuffer.substring(0, lineEnd));
	                	ControlActivity.controlInstance.javaProcessJSON(jo);
					} catch (JSONException e) {
		                if(D) Log.i(TAG, "JSON object creation failed");
		                Toast.makeText(getApplicationContext(), "JSON object creation failed", Toast.LENGTH_SHORT).show();
					}
                	msgBuffer.delete(0, lineEnd+1);
                    lineEnd = msgBuffer.indexOf("\n");
                }
                break;
            case MESSAGE_DEVICE_NAME:
                // save the connected device's name
                mConnectedDeviceName = msg.getData().getString(DEVICE_NAME);
                Toast.makeText(getApplicationContext(), "Connected to "
                               + mConnectedDeviceName, Toast.LENGTH_SHORT).show();
                ConfigActivity.txtName.setText(mConnectedDeviceName);
                break;
            case MESSAGE_TOAST:
                Toast.makeText(getApplicationContext(), msg.getData().getString(TOAST),
                               Toast.LENGTH_SHORT).show();
                break;
            }
        }
    };

    public void onActivityResult(int requestCode, int resultCode, Intent data) {
        if(D) Log.d(TAG, "onActivityResult " + resultCode);
        switch (requestCode) {
        case REQUEST_ENABLE_BT:
            // When the request to enable Bluetooth returns
            if (resultCode == Activity.RESULT_OK) {
                // Bluetooth is now enabled, so set up tabs
            	setupDemo();
            } else {
                // User did not enable Bluetooth or an error occurred
                Log.d(TAG, "BT not enabled");
                Toast.makeText(this, R.string.bt_not_enabled_leaving, Toast.LENGTH_SHORT).show();
                finish();
            }
        }
    }

    public static void connectDevice(String address) { 
        // Get the BluetoothDevice object
        BluetoothDevice device = mBluetoothAdapter.getRemoteDevice(address);
        // Attempt to connect to the device
        mService.connect(device);
    }


}

