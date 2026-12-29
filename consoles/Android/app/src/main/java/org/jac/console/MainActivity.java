/*
 * JAC - JSON Automation Console
 * File: MainActivity.java
 * Description: Native Android console and presentation controls.
 * Author: Paul Duke | Created: 2026-12-17
 * SPDX-License-Identifier: MIT
 */
package org.jac.console;

import android.Manifest;
import android.annotation.SuppressLint;
import android.app.Activity;
import android.app.AlertDialog;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothManager;
import android.content.ClipData;
import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.content.res.ColorStateList;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.graphics.Insets;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.provider.Settings;
import android.text.InputType;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.ViewConfiguration;
import android.view.inputmethod.InputMethodManager;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.widget.AdapterView;
import android.widget.ArrayAdapter;
import android.widget.BaseAdapter;
import android.widget.ListView;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.ImageButton;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.Spinner;
import android.widget.TextView;
import android.widget.Toast;
import org.jac.console.protocol.Protocol;
import org.jac.console.application.ScreenModel;
import org.jac.console.application.ScreenRenderer;
import org.jac.console.application.AppTheme;
import org.jac.console.application.ConsoleVersion;
import org.jac.console.session.Session;
import org.jac.console.session.StreamTransport;
import org.jac.console.session.DiagnosticLog;
import org.jac.console.session.ApplicationLog;
import java.io.IOException;
import java.io.OutputStream;
import java.io.OutputStreamWriter;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Collections;
import java.util.Comparator;
import java.util.List;
import java.util.function.Supplier;
import org.jac.console.session.TcpTransport;
import org.jac.console.transport.BluetoothTransport;
import org.jac.console.transport.UsbSerialSettings;
import org.jac.console.transport.UsbSerialTransport;

public final class MainActivity extends Activity {
    private static final String LAN_PERMISSION = "android.permission.ACCESS_LOCAL_NETWORK";
    private static final int LAN_REQUEST = 1, SAVE_LOG_REQUEST = 2;
    private static final int BT_SELECT_REQUEST = 3, BT_CONNECT_REQUEST = 4;
    private static final String[] BT_PERMISSIONS = {
            Manifest.permission.BLUETOOTH_CONNECT, Manifest.permission.BLUETOOTH_SCAN
    };
    private final Handler handler = new Handler(Looper.getMainLooper());
    private static final class Retained {
        Session session;
        final DiagnosticLog log = new DiagnosticLog();
        final ApplicationLog appLog = new ApplicationLog();
        String pendingSave;
        int page = 1;
        boolean compactToolbar;
    }
    private Retained retained;
    private SharedPreferences preferences;
    private LinearLayout shell, toolbar, statusRow;
    private FrameLayout pageHost;
    private StatusLeds leds;
    private final View[] pages = new View[4];
    private final ImageButton[] nav = new ImageButton[4];
    private ImageButton chromeToggle;
    private EditText host, port;
    private Spinner mode, transport;
    private LinearLayout tcpFields, btFields, usbFields;
    private TextView usbSelection;
    private Button chooseUsb;
    private EditText usbBaud;
    private Spinner usbData, usbParity, usbStop, usbFlow;
    private UsbSerialSettings.PortKey usbKey;
    private String usbName;
    private TextView btSelection;
    private Button chooseBluetooth, bluetoothSettings;
    private String btAddress, btName;
    private CheckBox autoConnect, autoReconnect, logCommunications, ignoreErrors;
    private Button connect, diagnosticConnect;
    private TextView title, status, footerStatus, footerErrors;
    private ScreenRenderer renderer;
    private Session renderedSession;
    private long renderedRevision=-1;
    private LinearLayout applicationPage;
    private ListView diagnostics;
    private TextView appLogText, appLogStatus;
    private ScrollView appLogScroll;
    private long appLogRevision=-1, lastAppLogRefresh;
    private LogAdapter logAdapter;
    private long logRevision = -1, lastDiagRefresh;
    private boolean permissionPending, shareInProgress;
    private Session.State lastState = Session.State.DISCONNECTED;

    private final Runnable refresh = new Runnable() {
        @Override public void run() {
            update();
            handler.postDelayed(this, 50);
        }
    };

    @Override protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        Object old = getLastNonConfigurationInstance();
        retained = old instanceof Retained ? (Retained) old : new Retained();
        preferences = getSharedPreferences("jac", MODE_PRIVATE);
        btAddress = preferences.getString("bt_address", "");
        btName = preferences.getString("bt_name", "");
        usbName = preferences.getString("usb_name", "");
        try {
            usbKey = new UsbSerialSettings.PortKey(preferences.getInt("usb_vendor", -1),
                    preferences.getInt("usb_product", -1), preferences.getInt("usb_port", -1));
        } catch (IllegalArgumentException e) { usbKey = null; }
        if (!(old instanceof Retained))
            retained.compactToolbar = preferences.getBoolean("compact_toolbar", false);

        retained.log.configure(preferences.getBoolean("log_communications", false),
                preferences.getBoolean("ignore_errors", false));

        shell = new LinearLayout(this);
        shell.setOrientation(LinearLayout.VERTICAL);
        shell.setBackgroundColor(Color.WHITE);
        if (Build.VERSION.SDK_INT >= 30) {
            getWindow().setDecorFitsSystemWindows(false);
            shell.setOnApplyWindowInsetsListener((view, windowInsets) -> {
                Insets i = windowInsets.getInsets(
                        WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
                view.setPadding(i.left, i.top, i.right, i.bottom);
                return windowInsets;
            });
        }
        buildToolbar();
        buildApplication();
        buildConfiguration();
        buildDiagnostics();
        buildApplicationLog();
        // All pages share the same measured viewport. Hiding a page neither
        // discards native controls nor changes their geometry.
        pageHost = new FrameLayout(this);
        for (View page : pages) {
            page.setVisibility(View.INVISIBLE);
            pageHost.addView(page, new FrameLayout.LayoutParams(-1, -1));
        }
        pageHost.addOnLayoutChangeListener((v,l,t,r,b,ol,ot,or,ob) -> updateDimensions());
        shell.addView(pageHost, new LinearLayout.LayoutParams(-1, 0, 1));
        buildStatusRow();
        applyToolbarMode();
        setContentView(shell);
        if (Build.VERSION.SDK_INT >= 30) {
            WindowInsetsController controller = getWindow().getInsetsController();
            if (controller != null) {
                int flags = WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS |
                        WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS;
                controller.setSystemBarsAppearance(flags, flags);
            }
        }
        shell.requestApplyInsets();
        showPage(retained.page);
        if (old != null && retained.session != null) lastState = retained.session.snapshot().state;
        if (old == null && saved == null && autoConnect.isChecked()
                && (usbSelected() ? usbKey != null
                    : bluetoothSelected() ? !btAddress.isEmpty() : !host.getText().toString().trim().isEmpty())) beginConnect();
    }

    private void buildToolbar() {
        toolbar = new LinearLayout(this);
        toolbar.setOrientation(LinearLayout.HORIZONTAL);
        toolbar.setGravity(Gravity.CENTER_VERTICAL);
        toolbar.setPadding(dp(6), 0, dp(4), 0);
        toolbar.setBackgroundColor(0xfff3f4f5);

        leds = new StatusLeds();
        toolbar.addView(leds, new LinearLayout.LayoutParams(dp(58), -1));

        title = label(ConsoleVersion.TITLE, 16);
        title.setSingleLine(true);
        title.setEllipsize(android.text.TextUtils.TruncateAt.END);
        title.setGravity(Gravity.CENTER);
        title.setPadding(dp(2), 0, dp(2), 0);
        toolbar.addView(title, new LinearLayout.LayoutParams(0, -1, 1));

        // Keep internal page IDs unchanged. Present the buttons in the Linux
        // order: application, application log, diagnostics, connection/device.
        String[] names = {"Application", "Connection / Device", "Diagnostics", "Application Log"};
        int[] icons = {R.drawable.nav_application, R.drawable.nav_comms, R.drawable.nav_diagnostics, R.drawable.nav_application_log};
        int[] order = {0, 3, 2, 1};
        for (int index : order) {
            ImageButton button = new ImageButton(this);
            nav[index] = button;
            button.setImageResource(icons[index]);
            button.setBackground(null);
            button.setScaleType(ImageView.ScaleType.FIT_CENTER);
            button.setPadding(dp(10), dp(12), dp(10), dp(12));
            button.setContentDescription(names[index]);
            button.setTooltipText(names[index]);
            button.setOnClickListener(v -> showPage(index));
            toolbar.addView(button, new LinearLayout.LayoutParams(dp(44), dp(48)));
        }

        chromeToggle = new ImageButton(this);
        chromeToggle.setScaleType(ImageView.ScaleType.FIT_CENTER);
        chromeToggle.setColorFilter(0xff303840);
        GradientDrawable mask = new GradientDrawable();
        mask.setCornerRadius(dp(5));
        mask.setColor(Color.WHITE);
        chromeToggle.setBackground(new RippleDrawable(ColorStateList.valueOf(0x22000000), null, mask));
        chromeToggle.setPadding(dp(10), dp(7), dp(10), dp(7));
        chromeToggle.setOnClickListener(v -> {
            retained.compactToolbar = !retained.compactToolbar;
            preferences.edit().putBoolean("compact_toolbar", retained.compactToolbar).apply();
            applyToolbarMode();
        });
        toolbar.addView(chromeToggle, new LinearLayout.LayoutParams(dp(40), -1));
        shell.addView(toolbar, new LinearLayout.LayoutParams(-1, dp(48)));
    }

    private void buildStatusRow() {
        statusRow = new LinearLayout(this);
        statusRow.setOrientation(LinearLayout.HORIZONTAL);
        statusRow.setGravity(Gravity.CENTER_VERTICAL);
        statusRow.setPadding(dp(8), dp(3), dp(8), dp(3));
        statusRow.setMinimumHeight(dp(26));
        statusRow.setBackgroundColor(0xfff3f4f5);

        footerStatus = label("Disconnected", 14);
        footerStatus.setSingleLine(true);
        footerStatus.setEllipsize(android.text.TextUtils.TruncateAt.END);
        footerStatus.setPadding(0, 0, dp(6), 0);
        statusRow.addView(footerStatus, new LinearLayout.LayoutParams(0, -2, 1));

        footerErrors = label("Errors: 0", 14);
        footerErrors.setTypeface(android.graphics.Typeface.DEFAULT, android.graphics.Typeface.BOLD);
        footerErrors.setTextColor(0xff137333);
        installErrorReset(footerErrors);
        statusRow.addView(footerErrors, new LinearLayout.LayoutParams(-2, -2));
        shell.addView(statusRow, new LinearLayout.LayoutParams(-1, -2));
    }

    private void applyToolbarMode() {
        boolean compact = retained.compactToolbar;
        toolbar.getLayoutParams().height = dp(compact ? 32 : 48);
        toolbar.requestLayout();
        for (ImageButton button : nav) button.setVisibility(compact ? View.GONE : View.VISIBLE);
        statusRow.setVisibility(compact ? View.GONE : View.VISIBLE);
        chromeToggle.setImageResource(compact ? R.drawable.nav_expand : R.drawable.nav_collapse);
        String hint = compact ? "Show navigation and status" : "Hide navigation and status";
        chromeToggle.setTooltipText(hint);
        chromeToggle.setContentDescription(hint);
    }

    private void updateNav(int page) {
        for (int i = 0; i < nav.length; ++i) {
            ImageButton button = nav[i];
            boolean selected = i == page;
            if (button.getBackground() != null && button.isSelected() == selected) continue;
            button.setSelected(selected);
            GradientDrawable background = new GradientDrawable();
            background.setCornerRadius(dp(5));
            background.setColor(selected ? 0xffd7e5f6 : Color.TRANSPARENT);
            GradientDrawable mask = new GradientDrawable();
            mask.setCornerRadius(dp(5));
            mask.setColor(Color.WHITE);
            button.setBackground(new RippleDrawable(ColorStateList.valueOf(0x22000000), background, mask));
            button.setPadding(dp(10), dp(12), dp(10), dp(12));
            button.setColorFilter(selected ? 0xff164b87 : 0xff303840);
        }
    }

    // Small indicator lamps never change layout. Only actual state/color
    // changes invalidate their drawing.
    private final class StatusLeds extends View {
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private Session.State state = Session.State.DISCONNECTED;
        private boolean tx, rx;
        StatusLeds() {
            super(MainActivity.this);
            setTooltipText("Connection / TX / RX");
            setContentDescription("Disconnected. TX idle. RX idle.");
            setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_YES);
        }
        void update(Session.State next, boolean transmit, boolean receive) {
            if (state == next && tx == transmit && rx == receive) return;
            state = next; tx = transmit; rx = receive;
            setContentDescription(state.name() + ". TX " + (tx ? "active" : "idle") +
                    ". RX " + (rx ? "active" : "idle"));
            invalidate();
        }
        @Override protected void onDraw(Canvas canvas) {
            super.onDraw(canvas);
            float d = getResources().getDisplayMetrics().density;
            float center = getHeight() * 0.5f - 4 * d;
            int connection = state == Session.State.READY ? 0xff16883e :
                    state == Session.State.DISCONNECTED ? 0xffc92e35 : 0xffd18b00;
            int[] colors = {connection, tx ? 0xffe19b00 : 0xffc1c3c6,
                    rx ? 0xff1786d5 : 0xffc1c3c6};
            paint.setTextAlign(Paint.Align.CENTER);
            paint.setTextSize(9 * d);
            for (int i = 0; i < 3; ++i) {
                float x = (i + 0.5f) * getWidth() / 3;
                paint.setColor(colors[i]);
                canvas.drawCircle(x, center, (i == 0 ? 6f : 4f) * d, paint);
                paint.setColor(0xff45494e);
                canvas.drawText(i == 0 ? "C" : i == 1 ? "TX" : "RX",
                        x, center + 13 * d, paint);
            }
        }
    }

    private LinearLayout page(int index) {
        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        LinearLayout content = new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);
        content.setPadding(dp(16), dp(14), dp(16), dp(14));
        scroll.addView(content);
        pages[index] = scroll;
        return content;
    }

    private TextView label(String text, int sp) {
        TextView view = new TextView(this);
        view.setText(text);
        view.setTextSize(sp);
        view.setTextColor(Color.BLACK);
        return view;
    }
    private void buildApplication() {
        applicationPage = page(0);
        applicationPage.setPadding(dp(3),dp(3),dp(3),dp(3));
        renderer = new ScreenRenderer(applicationPage,new ScreenRenderer.PressHandler() {
            @Override public void press(String id,long token) {
                Session s=retained.session;
                if (s!=null && !s.press(id,token)) Toast.makeText(MainActivity.this,"Control is no longer active",Toast.LENGTH_SHORT).show();
            }
            @Override public void change(String id,long token,long epoch,String value,boolean commit) {
                Session s=retained.session;
                if (s!=null) s.change(id,token,epoch,value,commit);
            }
        });
        renderer.setTheme(AppTheme.parse(preferences.getString("application_theme","Normal")));
    }

    private void buildConfiguration() {
        LinearLayout page = page(1);
        LinearLayout appearanceRow = new LinearLayout(this);
        appearanceRow.setOrientation(LinearLayout.HORIZONTAL);
        appearanceRow.setGravity(Gravity.CENTER_VERTICAL);
        TextView appearance = label("Appearance", 18);
        appearance.setTypeface(android.graphics.Typeface.DEFAULT, android.graphics.Typeface.BOLD);
        appearanceRow.addView(appearance, new LinearLayout.LayoutParams(0, -2, 1f));
        TextView version = label(ConsoleVersion.VERSION, 14);
        version.setGravity(Gravity.END | Gravity.CENTER_VERTICAL);
        version.setTextIsSelectable(true);
        appearanceRow.addView(version, new LinearLayout.LayoutParams(-2, -2));
        page.addView(appearanceRow);
        page.addView(label("Application theme", 14));
        Spinner theme = new Spinner(this);
        ArrayAdapter<String> themes = new ArrayAdapter<>(this, android.R.layout.simple_spinner_item,AppTheme.labels());
        themes.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        theme.setAdapter(themes);
        theme.setSelection(AppTheme.parse(preferences.getString("application_theme","Normal")).ordinal());
        page.addView(theme);
        theme.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            @Override public void onItemSelected(AdapterView<?> parent,View view,int position,long id) {
                AppTheme selected=AppTheme.values()[position];
                renderer.setTheme(selected);
                preferences.edit().putString("application_theme",selected.label).apply();
            }
            @Override public void onNothingSelected(AdapterView<?> parent) {}
        });
        status = label("Disconnected", 14);
        page.addView(status);
        page.addView(label("Transport", 14));
        transport = new Spinner(this);
        ArrayAdapter<String> transports = new ArrayAdapter<>(this, android.R.layout.simple_spinner_item,
                new String[]{"TCP/IP", "Bluetooth", "USB serial"});
        transports.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        transport.setAdapter(transports);
        String selectedTransport = preferences.getString("transport", "tcp");
        transport.setSelection("usb".equals(selectedTransport) ? 2 : "bluetooth".equals(selectedTransport) ? 1 : 0);
        page.addView(transport);

        tcpFields = new LinearLayout(this);
        tcpFields.setOrientation(LinearLayout.VERTICAL);
        page.addView(tcpFields);
        tcpFields.addView(label("Host or IP address", 14));
        host = new EditText(this);
        host.setSingleLine(true);
        host.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_URI);
        host.setHint("Enter host or IP address");
        host.setText(preferences.getString("host", ""));
        tcpFields.addView(host);
        tcpFields.addView(label("Port", 14));
        port = new EditText(this);
        port.setSingleLine(true);
        port.setInputType(InputType.TYPE_CLASS_NUMBER);
        port.setText(preferences.getString("port", "50000"));
        tcpFields.addView(port);

        btFields = new LinearLayout(this);
        btFields.setOrientation(LinearLayout.VERTICAL);
        page.addView(btFields);
        btFields.addView(label("Bluetooth Classic SPP", 14));
        btSelection = label("", 16);
        updateBluetoothSelection();
        btFields.addView(btSelection);
        chooseBluetooth = new Button(this);
        chooseBluetooth.setText("Select paired device");
        chooseBluetooth.setOnClickListener(v -> selectBluetooth());
        btFields.addView(chooseBluetooth);
        bluetoothSettings = new Button(this);
        bluetoothSettings.setText("Bluetooth settings");
        bluetoothSettings.setOnClickListener(v -> startActivity(new Intent(Settings.ACTION_BLUETOOTH_SETTINGS)));
        btFields.addView(bluetoothSettings);
        buildUsbFields(page);
        transport.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            @Override public void onItemSelected(AdapterView<?> parent, View view, int position, long id) {
                updateTransportFields();
            }
            @Override public void onNothingSelected(AdapterView<?> parent) { updateTransportFields(); }
        });
        updateTransportFields();
        page.addView(label("JSON mode", 14));
        mode = new Spinner(this);
        ArrayAdapter<String> adapter = new ArrayAdapter<>(this, android.R.layout.simple_spinner_item,
                new String[]{"Compact", "Verbose"});
        adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        mode.setAdapter(adapter);
        mode.setSelection(preferences.getBoolean("compact", true) ? 0 : 1);
        page.addView(mode);
        autoConnect = new CheckBox(this);
        autoConnect.setText("Auto connect on startup");
        autoConnect.setChecked(preferences.getBoolean("auto_connect", false));
        page.addView(autoConnect);
        autoReconnect = new CheckBox(this);
        autoReconnect.setText("Auto reconnect");
        autoReconnect.setChecked(preferences.getBoolean("auto_reconnect", true));
        page.addView(autoReconnect);
        connect = new Button(this);
        connect.setText("Connect");
        connect.setOnClickListener(v -> toggleConnection());
        page.addView(connect);
    }

    private void buildUsbFields(LinearLayout page) {
        usbFields = new LinearLayout(this);
        usbFields.setOrientation(LinearLayout.VERTICAL);
        page.addView(usbFields);
        usbFields.addView(label("USB port", 14));
        usbSelection = label("", 16);
        updateUsbSelection();
        usbFields.addView(usbSelection);
        chooseUsb = new Button(this);
        chooseUsb.setText("Select USB device");
        chooseUsb.setOnClickListener(v -> selectUsb());
        usbFields.addView(chooseUsb);
        usbFields.addView(label("Baud rate", 14));
        usbBaud = new EditText(this);
        usbBaud.setSingleLine(true);
        usbBaud.setInputType(InputType.TYPE_CLASS_NUMBER);
        usbBaud.setText(preferences.getString("usb_baud", "115200"));
        usbFields.addView(usbBaud);
        LinearLayout first = new LinearLayout(this);
        usbFields.addView(first);
        usbData = serialSpinner(first, "Data bits", new String[]{"5","6","7","8"}, "usb_data", 3);
        usbStop = serialSpinner(first, "Stop bits", new String[]{"1","1.5","2"}, "usb_stop", 0);
        LinearLayout second = new LinearLayout(this);
        usbFields.addView(second);
        usbParity = serialSpinner(second, "Parity", new String[]{"None","Odd","Even","Mark","Space"}, "usb_parity", 0);
        usbFlow = serialSpinner(second, "Flow control", new String[]{"None","RTS/CTS","DTR/DSR","XON/XOFF"}, "usb_flow", 0);
    }

    private Spinner serialSpinner(LinearLayout row, String title, String[] values, String key, int fallback) {
        LinearLayout column = new LinearLayout(this);
        column.setOrientation(LinearLayout.VERTICAL);
        row.addView(column, new LinearLayout.LayoutParams(0, -2, 1));
        column.addView(label(title, 14));
        Spinner result = new Spinner(this);
        ArrayAdapter<String> adapter = new ArrayAdapter<>(this, android.R.layout.simple_spinner_item, values);
        adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        result.setAdapter(adapter);
        int selection = preferences.getInt(key, fallback);
        result.setSelection(selection >= 0 && selection < values.length ? selection : fallback);
        column.addView(result);
        return result;
    }

    private void updateUsbSelection() {
        usbSelection.setText(usbKey == null ? "No device selected"
                : usbName.isEmpty() ? usbKey.label() : usbName);
    }

    private void selectUsb() {
        try {
            List<UsbSerialTransport.Choice> ports = UsbSerialTransport.list(this);
            if (ports.isEmpty()) {
                new AlertDialog.Builder(this).setMessage("No supported USB serial device attached. Check USB host/OTG.")
                        .setPositiveButton("OK", null).show();
                return;
            }
            String[] labels = new String[ports.size()];
            for (int i = 0; i < ports.size(); ++i) labels[i] = ports.get(i).label;
            new AlertDialog.Builder(this).setTitle("USB serial devices")
                    .setItems(labels, (dialog, which) -> {
                        UsbSerialTransport.Choice choice = ports.get(which);
                        usbKey = choice.key;
                        usbName = choice.label;
                        updateUsbSelection();
                        savePreferences();
                    }).setNegativeButton("Cancel", null).show();
        } catch (IOException | RuntimeException e) {
            new AlertDialog.Builder(this).setMessage("USB enumeration failed: " + e.getMessage())
                    .setPositiveButton("OK", null).show();
        }
    }

    private void buildApplicationLog() {
        LinearLayout page=new LinearLayout(this);
        page.setOrientation(LinearLayout.VERTICAL);
        page.setPadding(dp(6),dp(4),dp(6),dp(4));
        pages[3]=page;
        LinearLayout actions=new LinearLayout(this);
        diagnosticButton(actions,"Clear",()-> { retained.appLog.clear(); updateApplicationLog(); });
        diagnosticButton(actions,"Copy",()-> {
            android.content.ClipboardManager clipboard=(android.content.ClipboardManager)getSystemService(CLIPBOARD_SERVICE);
            try {
                clipboard.setPrimaryClip(ClipData.newPlainText("JAC Application Log",retained.appLog.snapshot().text));
            } catch (RuntimeException e) {
                Toast.makeText(this,"Unable to copy log; use Save or Share",Toast.LENGTH_LONG).show();
            }
        });
        diagnosticButton(actions,"Save",()->saveLog(true));
        diagnosticButton(actions,"Share",()->shareLog(true));
        page.addView(actions);
        appLogStatus=label("",12); appLogStatus.setVisibility(View.GONE);
        page.addView(appLogStatus);
        appLogScroll=new ScrollView(this);
        appLogScroll.setFillViewport(true);
        appLogText=label("",12);
        appLogText.setTypeface(android.graphics.Typeface.MONOSPACE);
        appLogText.setTextIsSelectable(true);
        appLogText.setGravity(Gravity.TOP|Gravity.START);
        appLogScroll.addView(appLogText,new ScrollView.LayoutParams(-1,-2));
        page.addView(appLogScroll,new LinearLayout.LayoutParams(-1,0,1));
    }
    private void updateApplicationLog() {
        lastAppLogRefresh=SystemClock.uptimeMillis();
        ApplicationLog.Snapshot snapshot=retained.appLog.snapshotAfter(appLogRevision);
        if (snapshot==null) return;
        appLogRevision=snapshot.revision;
        boolean follow=!appLogScroll.canScrollVertically(1);
        appLogText.setText(snapshot.text);
        appLogStatus.setText("Log full — some incoming text rejected. Save and clear.");
        appLogStatus.setVisibility(snapshot.full?View.VISIBLE:View.GONE);
        if (follow) appLogScroll.post(()->appLogScroll.fullScroll(View.FOCUS_DOWN));
    }

    private void buildDiagnostics() {
        // The controls remain visible while the native list scrolls independently.
        LinearLayout page = new LinearLayout(this);
        page.setOrientation(LinearLayout.VERTICAL);
        page.setPadding(dp(6), dp(4), dp(6), dp(4));
        pages[2] = page;

        LinearLayout options = new LinearLayout(this);
        options.setOrientation(LinearLayout.HORIZONTAL);
        logCommunications = new CheckBox(this);
        logCommunications.setText("Log communications");
        logCommunications.setTextSize(14);
        logCommunications.setChecked(preferences.getBoolean("log_communications", false));
        options.addView(logCommunications, new LinearLayout.LayoutParams(0, -2, 1.25f));
        ignoreErrors = new CheckBox(this);
        ignoreErrors.setText("Ignore errors");
        ignoreErrors.setTextSize(14);
        ignoreErrors.setChecked(preferences.getBoolean("ignore_errors", false));
        options.addView(ignoreErrors, new LinearLayout.LayoutParams(0, -2, 1));
        logCommunications.setOnCheckedChangeListener((view, checked) -> updateLogPreferences());
        ignoreErrors.setOnCheckedChangeListener((view, checked) -> updateLogPreferences());
        page.addView(options);

        LinearLayout actions = new LinearLayout(this);
        actions.setOrientation(LinearLayout.HORIZONTAL);
        diagnosticButton(actions, "Clear", () -> {
            retained.log.clear();
            updateDiagnostics();
        });
        diagnosticButton(actions, "Save", this::saveLog);
        diagnosticButton(actions, "Share", this::shareLog);
        diagnosticConnect = diagnosticButton(actions, "Connect", this::toggleConnection);
        // Reserve room for the longer Disconnect label at phone widths.
        diagnosticConnect.setLayoutParams(new LinearLayout.LayoutParams(0, dp(44), 1.6f));
        page.addView(actions);

        diagnostics = new ListView(this);
        diagnostics.setDivider(null);
        diagnostics.setDividerHeight(0);
        diagnostics.setTranscriptMode(ListView.TRANSCRIPT_MODE_NORMAL);
        logAdapter = new LogAdapter();
        diagnostics.setAdapter(logAdapter);
        page.addView(diagnostics, new LinearLayout.LayoutParams(-1, 0, 1));
    }

    private Button diagnosticButton(LinearLayout row, String text, Runnable action) {
        Button button = new Button(this);
        button.setText(text);
        button.setAllCaps(false);
        button.setTextSize(14);
        button.setOnClickListener(v -> action.run());
        row.addView(button, new LinearLayout.LayoutParams(0, dp(44), 1));
        return button;
    }

    private void updateLogPreferences() {
        boolean logging = logCommunications.isChecked(), ignore = ignoreErrors.isChecked();
        retained.log.configure(logging, ignore);
        preferences.edit().putBoolean("log_communications", logging)
                .putBoolean("ignore_errors", ignore).apply();
    }

    private void installErrorReset(TextView view) {
        view.setTooltipText("Double-tap to reset error count");
        final long[] previous = {0};
        view.setOnClickListener(v -> {
            long now = SystemClock.uptimeMillis();
            if (previous[0] != 0 && now - previous[0] <= ViewConfiguration.getDoubleTapTimeout()) {
                previous[0] = 0;
                retained.log.resetErrors();
                update();
            } else previous[0] = now;
        });
    }

    private void showErrorCount(TextView view, long errors) {
        setTextIfChanged(view, "Errors: " + errors);
        int color = errors == 0 ? 0xff137333 : 0xffc92e35;
        if (view.getCurrentTextColor() != color) view.setTextColor(color);
    }

    private final class LogAdapter extends BaseAdapter {
        private List<DiagnosticLog.Entry> entries = Collections.emptyList();
        void replace(List<DiagnosticLog.Entry> next) {
            entries = next;
            notifyDataSetChanged();
        }
        @Override public int getCount() { return entries.size(); }
        @Override public Object getItem(int index) { return entries.get(index); }
        @Override public long getItemId(int index) { return index; }
        @Override public boolean areAllItemsEnabled() { return false; }
        @Override public boolean isEnabled(int index) { return false; }
        @Override public View getView(int index, View recycled, ViewGroup parent) {
            TextView text = recycled instanceof TextView ? (TextView)recycled : label("", 12);
            text.setTypeface(android.graphics.Typeface.MONOSPACE);
            text.setPadding(dp(2), dp(2), dp(2), dp(2));
            DiagnosticLog.Entry entry = entries.get(index);
            text.setTextColor(entry.kind == DiagnosticLog.Kind.ERROR ? 0xffc92e35 : Color.BLACK);
            text.setText(entry.text);
            return text;
        }
    }

    private void saveLog() { saveLog(false); }
    private void saveLog(boolean application) {
        if (retained.pendingSave != null) return;
        retained.pendingSave = application?retained.appLog.snapshot().text:retained.log.snapshot().text();
        Intent intent = new Intent(Intent.ACTION_CREATE_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("text/plain");
        intent.putExtra(Intent.EXTRA_TITLE, LogShareProvider.suggestedName(application));
        try { startActivityForResult(intent, SAVE_LOG_REQUEST); }
        catch (RuntimeException e) {
            retained.pendingSave = null;
            Toast.makeText(this, "Unable to open save location", Toast.LENGTH_SHORT).show();
        }
    }

    @Override protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request != SAVE_LOG_REQUEST) return;
        String snapshot = retained.pendingSave;
        retained.pendingSave = null;
        if (result != RESULT_OK || data == null || data.getData() == null) return;
        Context context = getApplicationContext();
        Uri uri = data.getData();
        new Thread(() -> {
            String message = "Log saved";
            try {
                if (snapshot == null) throw new IOException("Save snapshot unavailable");
                OutputStream stream = context.getContentResolver().openOutputStream(uri, "wt");
                if (stream == null) throw new IOException("Cannot open save location");
                try (OutputStreamWriter out = new OutputStreamWriter(stream, StandardCharsets.UTF_8)) {
                    out.write(snapshot);
                }
            } catch (IOException | RuntimeException e) { message = "Unable to save log"; }
            String notice = message;
            new Handler(Looper.getMainLooper()).post(() -> Toast.makeText(context, notice, Toast.LENGTH_SHORT).show());
        }, "JAC-save-log").start();
    }

    private void shareLog() { shareLog(false); }
    private void shareLog(boolean application) {
        if (shareInProgress) return;
        shareInProgress = true;
        String snapshot = application?retained.appLog.snapshot().text:retained.log.snapshot().text();
        Context context = getApplicationContext();
        new Thread(() -> {
            try {
                Uri uri = LogShareProvider.createText(context, snapshot, application);
                runOnUiThread(() -> {
                    shareInProgress = false;
                    if (isDestroyed() || isFinishing()) return;
                    Intent intent = new Intent(Intent.ACTION_SEND);
                    intent.setType("text/plain");
                    intent.putExtra(Intent.EXTRA_STREAM, uri);
                    intent.setClipData(ClipData.newRawUri("JAC log", uri));
                    intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
                    try { startActivity(Intent.createChooser(intent, "Share JAC log")); }
                    catch (RuntimeException e) {
                        Toast.makeText(this, "Unable to share log", Toast.LENGTH_SHORT).show();
                    }
                });
            } catch (IOException | RuntimeException e) {
                runOnUiThread(() -> {
                    shareInProgress = false;
                    if (!isDestroyed()) Toast.makeText(this, "Unable to export log", Toast.LENGTH_SHORT).show();
                });
            }
        }, "JAC-share-log").start();
    }

    private void showPage(int page) {
        if (retained.page == 1 && page != 1 && pages[1].getVisibility() == View.VISIBLE) {
            View focused = getCurrentFocus();
            if (focused instanceof EditText) {
                ((InputMethodManager)getSystemService(INPUT_METHOD_SERVICE))
                        .hideSoftInputFromWindow(focused.getWindowToken(), 0);
                focused.clearFocus();
            }
        }
        retained.page = page;
        for (int i = 0; i < pages.length; ++i) {
            int visibility = i == page ? View.VISIBLE : View.INVISIBLE;
            if (pages[i].getVisibility() != visibility) pages[i].setVisibility(visibility);
        }
        updateNav(page);
        if (page == 2) updateDiagnostics();
        if (page == 3) updateApplicationLog();
    }

    private void updateDimensions() {
        if (retained.session == null || pageHost.getWidth() == 0 || pageHost.getHeight() == 0) return;
        float density = getResources().getDisplayMetrics().density;
        retained.session.screen().dimensions(Math.round(pageHost.getWidth()/density),
                Math.round(pageHost.getHeight()/density));
    }

    private static void setTextIfChanged(TextView view, String value) {
        if (!value.contentEquals(view.getText())) view.setText(value);
    }

    private static void setEnabledIfChanged(View view, boolean enabled) {
        if (view.isEnabled() != enabled) view.setEnabled(enabled);
    }

    private void updateDiagnostics() {
        lastDiagRefresh = SystemClock.uptimeMillis();
        DiagnosticLog.Snapshot log = retained.log.snapshotAfter(logRevision);
        if (log != null) {
            boolean follow = logAdapter.getCount() == 0 ||
                    diagnostics.getLastVisiblePosition() == logAdapter.getCount() - 1;
            logRevision = log.revision;
            logAdapter.replace(log.entries);
            if (follow && logAdapter.getCount() > 0) diagnostics.setSelection(logAdapter.getCount() - 1);
        }
    }

    private void savePreferences() {
        preferences.edit().putString("transport", usbSelected() ? "usb" : bluetoothSelected() ? "bluetooth" : "tcp")
                .putInt("usb_vendor", usbKey == null ? -1 : usbKey.vendor())
                .putInt("usb_product", usbKey == null ? -1 : usbKey.product())
                .putInt("usb_port", usbKey == null ? -1 : usbKey.port())
                .putString("usb_name", usbName)
                .putString("usb_baud", usbBaud.getText().toString().trim())
                .putInt("usb_data", usbData.getSelectedItemPosition())
                .putInt("usb_stop", usbStop.getSelectedItemPosition())
                .putInt("usb_parity", usbParity.getSelectedItemPosition())
                .putInt("usb_flow", usbFlow.getSelectedItemPosition())
                .putString("bt_address", btAddress).putString("bt_name", btName)
                .putString("host", host.getText().toString().trim())
                .putString("port", port.getText().toString())
                .putBoolean("compact", mode.getSelectedItemPosition() == 0)
                .putBoolean("auto_connect", autoConnect.isChecked())
                .putBoolean("auto_reconnect", autoReconnect.isChecked()).apply();
    }

    private boolean bluetoothSelected() { return transport.getSelectedItemPosition() == 1; }
    private boolean usbSelected() { return transport.getSelectedItemPosition() == 2; }

    private void updateTransportFields() {
        tcpFields.setVisibility(!bluetoothSelected() && !usbSelected() ? View.VISIBLE : View.GONE);
        btFields.setVisibility(bluetoothSelected() ? View.VISIBLE : View.GONE);
        usbFields.setVisibility(usbSelected() ? View.VISIBLE : View.GONE);
    }

    private void updateBluetoothSelection() {
        btSelection.setText(btAddress.isEmpty() ? "No device selected"
                : btName.isEmpty() ? btAddress : btName + "\n" + btAddress);
    }

    private BluetoothAdapter bluetoothAdapter() {
        BluetoothManager manager = getSystemService(BluetoothManager.class);
        return manager == null ? null : manager.getAdapter();
    }

    private boolean hasBluetoothPermissions() {
        if (Build.VERSION.SDK_INT < 31) return true;
        for (String permission : BT_PERMISSIONS)
            if (checkSelfPermission(permission) != PackageManager.PERMISSION_GRANTED) return false;
        return true;
    }

    private void bluetoothPermission(int code) {
        permissionPending = true;
        requestPermissions(BT_PERMISSIONS, code);
        update();
    }

    private void selectBluetooth() {
        if (permissionPending) return;
        if (!hasBluetoothPermissions()) { bluetoothPermission(BT_SELECT_REQUEST); return; }
        showPairedDevices();
    }

    @SuppressLint("MissingPermission")
    private void showPairedDevices() {
        BluetoothAdapter adapter = bluetoothAdapter();
        try {
            if (adapter == null || !adapter.isEnabled()) {
                new AlertDialog.Builder(this).setMessage(adapter == null ? "Bluetooth unavailable"
                        : "Turn on Bluetooth in Android settings.")
                        .setPositiveButton("OK", null).show();
                return;
            }
            List<BluetoothDevice> devices = new ArrayList<>(adapter.getBondedDevices());
            devices.removeIf(device -> device.getType() == BluetoothDevice.DEVICE_TYPE_LE);
            devices.sort(Comparator.comparing(BluetoothDevice::getAddress));
            if (devices.isEmpty()) {
                new AlertDialog.Builder(this).setMessage("No paired Classic Bluetooth devices. Pair in Android Bluetooth settings.")
                        .setPositiveButton("OK", null).show();
                return;
            }
            String[] labels = new String[devices.size()];
            String[] names = new String[devices.size()];
            for (int i = 0; i < devices.size(); ++i) {
                BluetoothDevice device = devices.get(i);
                String name = device.getName();
                names[i] = name == null ? "" : name;
                labels[i] = names[i].isEmpty() ? device.getAddress() : names[i] + "  (" + device.getAddress() + ")";
            }
            new AlertDialog.Builder(this).setTitle("Paired Bluetooth devices")
                    .setItems(labels, (dialog, which) -> {
                        btAddress = devices.get(which).getAddress();
                        btName = names[which];
                        updateBluetoothSelection();
                        preferences.edit().putString("bt_address", btAddress).putString("bt_name", btName).apply();
                    }).setNegativeButton("Cancel", null).show();
        } catch (SecurityException e) {
            Toast.makeText(this, "Bluetooth permission required", Toast.LENGTH_SHORT).show();
        }
    }

    private void toggleConnection() {
        Session s = retained.session;
        if (s != null && s.snapshot().state != Session.State.DISCONNECTED) {
            s.stop();
            update();
        } else beginConnect();
    }

    private void beginConnect() {
        if (permissionPending || (retained.session != null &&
                retained.session.snapshot().state != Session.State.DISCONNECTED)) return;
        if (usbSelected()) {
            if (usbKey == null) { showPage(1); selectUsb(); return; }
            int baud;
            try { baud = Integer.parseInt(usbBaud.getText().toString().trim()); }
            catch (NumberFormatException e) { baud = 0; }
            if (baud < 300 || baud > 4_000_000) {
                showPage(1);
                usbBaud.setError("Enter baud from 300 to 4000000");
                usbBaud.requestFocus();
                return;
            }
            UsbSerialSettings serial = new UsbSerialSettings(usbKey, baud, 5 + usbData.getSelectedItemPosition(),
                    UsbSerialSettings.Parity.values()[usbParity.getSelectedItemPosition()],
                    UsbSerialSettings.StopBits.values()[usbStop.getSelectedItemPosition()],
                    UsbSerialSettings.Flow.values()[usbFlow.getSelectedItemPosition()]);
            savePreferences();
            Context context = getApplicationContext();
            retained.log.info("USB serial " + serial.key.label() + " at " + serial.baud + " baud");
            startSession(() -> new UsbSerialTransport(context, serial));
            return;
        }
        if (bluetoothSelected()) {
            if (btAddress.isEmpty()) { showPage(1); selectBluetooth(); return; }
            savePreferences();
            if (!hasBluetoothPermissions()) { bluetoothPermission(BT_CONNECT_REQUEST); return; }
            final BluetoothAdapter adapter = bluetoothAdapter();
            final String address = btAddress;
            retained.log.info("Bluetooth SPP " + address);
            startSession(() -> new BluetoothTransport(adapter, address));
            return;
        }
        String address = host.getText().toString().trim();
        int number;
        try { number = Integer.parseInt(port.getText().toString().trim()); }
        catch (NumberFormatException e) { number = 0; }
        if (address.isEmpty()) {
            showPage(1); host.setError("Enter host or IP address"); host.requestFocus(); return;
        }
        if (number < 1 || number > 65535) {
            showPage(1); port.setError("Enter port from 1 to 65535"); port.requestFocus(); return;
        }
        savePreferences();
        if (Build.VERSION.SDK_INT >= 37 && checkSelfPermission(LAN_PERMISSION) != PackageManager.PERMISSION_GRANTED) {
            permissionPending = true;
            requestPermissions(new String[]{LAN_PERMISSION}, LAN_REQUEST);
            update();
            return;
        }
        final int selectedPort = number;
        retained.log.info("TCP/IP " + address + ":" + selectedPort);
        startSession(() -> new TcpTransport(address, selectedPort));
    }

    private void startSession(Supplier<StreamTransport> factory) {
        Protocol.Mode selectedMode = mode.getSelectedItemPosition() == 0
                ? Protocol.Mode.COMPACT : Protocol.Mode.VERBOSE;
        retained.session = new Session(factory, selectedMode, autoReconnect.isChecked(), retained.log, retained.appLog);
        retained.session.start();
        update();
    }

    @Override public void onRequestPermissionsResult(int request, String[] permissions, int[] results) {
        super.onRequestPermissionsResult(request, permissions, results);
        if (request == LAN_REQUEST) {
            permissionPending = false;
            if (results.length > 0 && results[0] == PackageManager.PERMISSION_GRANTED && !bluetoothSelected() && !usbSelected()) beginConnect();
            else if (!bluetoothSelected() && !usbSelected()) Toast.makeText(this, "Local network permission required for LAN connections", Toast.LENGTH_LONG).show();
        } else if (request == BT_SELECT_REQUEST || request == BT_CONNECT_REQUEST) {
            permissionPending = false;
            if (!bluetoothSelected()) return;
            if (hasBluetoothPermissions()) {
                if (request == BT_SELECT_REQUEST) showPairedDevices();
                else beginConnect();
            } else Toast.makeText(this, "Nearby devices permission required for Bluetooth", Toast.LENGTH_LONG).show();
        }
    }

    private void update() {
        Session s = retained.session;
        Session.Snapshot snapshot = s == null ? null : s.snapshot();
        Session.State state = snapshot == null ? Session.State.DISCONNECTED : snapshot.state;
        boolean active = state != Session.State.DISCONNECTED;
        boolean stopping = s != null && s.stopping();
        String message;
        switch (state) {
            case CONNECTING: message = "Connecting"; break;
            case WAITING: message = "Waiting for DATETIME"; break;
            case READY: message = "Connected — synchronized"; break;
            case RETRY_WAIT: message = "Connection lost — retrying"; break;
            case STOPPING: message = "Disconnecting"; break;
            default: message = "Disconnected";
        }
        if (stopping) message = "Disconnecting";
        setTextIfChanged(status, message);
        setTextIfChanged(footerStatus, state == Session.State.READY && !stopping ? "Connected" : message);
        showErrorCount(footerErrors, retained.log.errors());
        int color = state == Session.State.READY ? 0xff137333 : Color.BLACK;
        if (status.getCurrentTextColor() != color) status.setTextColor(color);
        leds.update(state, snapshot != null && snapshot.txActive, snapshot != null && snapshot.rxActive);
        boolean editable = !active && !permissionPending;
        setEnabledIfChanged(transport, editable);
        setEnabledIfChanged(chooseBluetooth, editable);
        setEnabledIfChanged(bluetoothSettings, editable);
        setEnabledIfChanged(chooseUsb, editable);
        setEnabledIfChanged(usbBaud, editable);
        setEnabledIfChanged(usbData, editable);
        setEnabledIfChanged(usbStop, editable);
        setEnabledIfChanged(usbParity, editable);
        setEnabledIfChanged(usbFlow, editable);
        setEnabledIfChanged(host, editable);
        setEnabledIfChanged(port, editable);
        setEnabledIfChanged(mode, editable);
        setEnabledIfChanged(autoConnect, editable);
        setEnabledIfChanged(autoReconnect, editable);
        String action = active ? "Disconnect" : "Connect";
        boolean enabled = !stopping && state != Session.State.STOPPING && !permissionPending;
        setTextIfChanged(connect, action);
        setEnabledIfChanged(connect, enabled);
        setTextIfChanged(diagnosticConnect, action);
        setEnabledIfChanged(diagnosticConnect, enabled);
        // Avoid remeasuring the diagnostic log on every poll behind the app.
        if (retained.page == 2 && SystemClock.uptimeMillis() - lastDiagRefresh >= 200)
            updateDiagnostics();
        if (retained.page == 3 && SystemClock.uptimeMillis()-lastAppLogRefresh>=200) updateApplicationLog();
        if (s!=renderedSession) {
            renderedSession=s; renderedRevision=-1; renderer.clear();
            updateDimensions();
        }
        if (s!=null) {
            ScreenModel.Snapshot screen=s.screen().snapshotAfter(renderedRevision);
            if (screen!=null) {
                renderedRevision=screen.revision;
                setTextIfChanged(title, screen.title);
                renderer.render(screen);
            }
        }
        if (lastState != state) {
            if (state == Session.State.READY) showPage(0);
            else if (lastState == Session.State.READY && retained.page == 0) showPage(2);
            lastState = state;
        }
    }

    @Override protected void onStart() {
        super.onStart();
        handler.post(refresh);
    }
    @Override protected void onStop() {
        handler.removeCallbacks(refresh);
        savePreferences();
        super.onStop();
    }
    @Override public Object onRetainNonConfigurationInstance() { return retained; }
    @Override protected void onDestroy() {
        if (!isChangingConfigurations() && retained.session != null) retained.session.stop();
        super.onDestroy();
    }
    private int dp(int value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }
}
