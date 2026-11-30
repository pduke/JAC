package app.QaR5SWZFLJ.jsonguiconsole; 

import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.DataInputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStreamWriter;
import java.security.cert.CertificateException;
import java.security.cert.CertificateFactory;
import java.security.cert.X509Certificate;
import java.util.Calendar;
import java.util.Date;
import java.util.Enumeration;
import java.util.regex.Pattern;

import org.json.JSONException;
import org.json.JSONObject;

import dalvik.system.DexFile;

import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Message;
import android.app.ActionBar;
import android.app.Activity;
import android.app.TabActivity;
import android.text.format.DateFormat;
import android.util.Config;
import android.util.Log;
import android.view.LayoutInflater;
import android.view.Menu;
import android.view.MenuInflater;
import android.view.MenuItem;
import android.view.View;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.ApplicationInfo;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.content.pm.PackageManager.NameNotFoundException;
import android.content.pm.Signature;
import android.content.res.AssetManager;
import android.widget.ImageView;
import android.widget.TabHost;
import android.widget.TextView;
import android.widget.Toast;

//public class MainActivity extends Activity {
public class MainActivity extends TabActivity {
	private static final String TAG = "CmdDemo";
    public static final boolean D = true;
    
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
        setTitle(R.string.app_title);
        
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

//        Log.e(TAG, DateFormat.format("yyyy-MM-dd hh:mm:ss", new java.util.Date()).toString());
        
        String name = getBaseContext().getPackageName();
        if(D) Log.e(TAG, name);
        PackageInfo pinfo = null;
		try {
			pinfo = getBaseContext().getPackageManager().getPackageInfo(getBaseContext().getPackageName(),PackageManager.GET_SIGNATURES);
	        Signature signatures[] = pinfo.signatures;
	         
	        for ( int i = 0; i < signatures.length;i++){
	            Log.d(TAG,signatures[i].toCharsString());
	            CertificateFactory cf = CertificateFactory.getInstance("X.509");
	            ByteArrayInputStream stream = new ByteArrayInputStream(signatures[i].toByteArray());
	            X509Certificate cert = (X509Certificate) cf.generateCertificate(stream); 	
	            Log.d(TAG,cert.getIssuerX500Principal().toString());
	            }
		} catch (NameNotFoundException e) {
			// TODO Auto-generated catch block
			e.printStackTrace();
		} catch (CertificateException e) {
			// TODO Auto-generated catch block
			e.printStackTrace();
		}
		if(D) Log.e(TAG, "hashCode " + this.hashCode());
		if(D) Log.e(TAG, "cf.hashCode " + ConfigActivity.cf.hashCode());
		
		PackageManager pm = getPackageManager();
		ApplicationInfo app = null;
		try {
			app = pm.getApplicationInfo(getBaseContext().getPackageName(), 0);
			Log.d(TAG, "package: " + app.packageName);
			Log.d(TAG, "hashCode: " + app.hashCode());
			Log.d(TAG, "dataDir: " + app.dataDir);
			Log.d(TAG, "sourceDir: " + app.sourceDir);
			Log.d(TAG, "nativeLibraryDir: " + app.nativeLibraryDir);
			Log.d(TAG, "publicSourceDir: " + app.publicSourceDir);
		} catch (NameNotFoundException e) {
			// TODO Auto-generated catch block
			e.printStackTrace();
		}
		File dir = new File(app.dataDir, "files");
        if (dir.exists()) {
            for (File f : dir.listFiles()) {
                name = f.getName();
    			Log.d(TAG, "getName(): " + f.getName());
            }
        }
		Log.d(TAG, "java.class.path: " + System.getProperty("java.class.path"));
		Log.d(TAG, "path.separator(): " + System.getProperty("path.separator", ":"));
		Log.d(TAG, "Pattern.quote(separator): " + Pattern.quote(System.getProperty("path.separator", ":")));
		Log.d(TAG, "getClassPath(): " + getClassPath());
		for (String entryName : getClassPath()) {
			Log.d(TAG, "entryName: " + entryName);
			
		}
		try {
			findClassesInApk(app.sourceDir,app.packageName);
		} catch (IOException e) {
			// TODO Auto-generated catch block
			e.printStackTrace();
		}
	}
    /**
     * Finds all classes and sub packages that are below the packageName and
     * add them to the respective sets. Searches the package in a single apk file.
     */
    private void findClassesInApk(String apkPath, String packageName)
            throws IOException {
 
        DexFile dexFile = null;
        try {
            dexFile = new DexFile(apkPath);
            Enumeration<String> apkClassNames = dexFile.entries();
            while (apkClassNames.hasMoreElements()) {
                String className = apkClassNames.nextElement();
    			Log.d(TAG, "className: " + className);
            }
        } catch (IOException e) {
            if (Config.LOGV) {
                Log.w(TAG, "Error finding classes at apk path: " + apkPath, e);
            }
        } finally {
            if (dexFile != null) {
                // Todo: figure out why closing causes a dalvik error resulting in vm shutdown.
//                dexFile.close();
            }
        }
    }

    private static String[] getClassPath() {
        String classPath = System.getProperty("java.class.path");
        String separator = System.getProperty("path.separator", ":");
        return classPath.split(Pattern.quote(separator));
    }

    
	 // Initiating Menu XML file (activity_main.xml)  
    @Override
    public boolean onCreateOptionsMenu(Menu menu)
    {
        MenuInflater menuInflater = getMenuInflater();
        menuInflater.inflate(R.menu.activity_main, menu);
        return true;
    }
 
    @Override
    public boolean onOptionsItemSelected(MenuItem item)
    {
 
        switch (item.getItemId())
        {
        case R.id.menu_send_source:
            if(D) Log.e(TAG, "menu_send_source");
			Intent share = new Intent(Intent.ACTION_SEND);
			share.setType("application/zip");
			share.putExtra(Intent.EXTRA_SUBJECT, "JAC_test.c source");
			try {
				share.putExtra(Intent.EXTRA_TEXT, readTxt(this, "README"));
			} catch (IOException e) {
				share.putExtra(Intent.EXTRA_TEXT, "README could not be found.");
			}
			share.putExtra(Intent.EXTRA_STREAM, Uri.parse("content://app.QaR5SWZFLJ.jsonguiconsole/JAC_test.zip"));
			startActivity(Intent.createChooser(share, getResources().getString(R.string.menu_send_source)));
			return true;
 
        default:
            return super.onOptionsItemSelected(item);
        }
    }    
 
		public static String readTxt(Context context, String fileName) throws IOException{
	    try {           
	        AssetManager am = context.getAssets();
	        InputStream is = am.open(fileName);         
	        ByteArrayOutputStream byteArrayOutputStream = new ByteArrayOutputStream();          
	        int i= is.read(); 
	        while (i != -1){
	            byteArrayOutputStream.write(i);
	            i = is.read();
	        }
	        is.close();                     
	        return byteArrayOutputStream.toString();
	    } catch (Exception e) {return null;}
	}
	
	@Override
	protected void onDestroy(){
        if(D) Log.e(TAG, "+++ ON DESTROY +++");
        super.onDestroy();
        
        // stop connections
        disconnect();
    }
 
    @Override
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
    
    @Override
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
       // first time the app runs device name will be null
        if(settings.getString("txtName", "").isEmpty()){
        	ConfigActivity.btnConnect.setEnabled(false);
        	ConfigActivity.chkLogJSON.setChecked(true);
        }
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
 						ControlActivity.controlInstance.javaProcessJSON("{\"EXE\":\"BLANK\"}");
 					} catch (JSONException e1) {
 					}
                    try {
                    	clientMsg.put("EXE", "SCREEN");
					} catch (JSONException e) {
					}
                    mService.write((clientMsg.toString()+"\n").getBytes());
                    CmdActivity.addToList("<connected to " + mConnectedDeviceName + ">\n");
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
                    try {
						ControlActivity.controlInstance.javaProcessJSON("{\"EXE\":\"BLANK\"}");
					} catch (JSONException e1) {
					}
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
                msgBuffer.append(readMessage);
                int lineEnd = msgBuffer.indexOf("\n");
                while(lineEnd != -1){
                    CmdActivity.addToList(msgBuffer.substring(0, lineEnd+1).toString());
                	try {
                        if(D) Log.i(TAG, "JSON: " + msgBuffer.substring(0, lineEnd));
	                	ControlActivity.controlInstance.javaProcessJSON(msgBuffer.substring(0, lineEnd).toString());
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

    @Override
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

