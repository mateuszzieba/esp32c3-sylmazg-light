package pl.sylmazg.light;

import android.Manifest;
import android.app.Activity;
import android.os.Bundle;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.bluetooth.*;
import android.bluetooth.le.*;
import android.net.nsd.NsdManager;
import android.net.nsd.NsdServiceInfo;
import android.webkit.*;
import android.view.Window;
import java.net.*;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.*;
import org.json.JSONObject;

public class MainActivity extends Activity {
    private static final UUID SERVICE = UUID.fromString("93d86001-8261-484e-a460-8107f637b9b0");
    private static final UUID COMMAND = UUID.fromString("93d86002-8261-484e-a460-8107f637b9b0");
    private static final UUID STATUS = UUID.fromString("93d86003-8261-484e-a460-8107f637b9b0");
    private static final UUID ADDRESS = UUID.fromString("93d86004-8261-484e-a460-8107f637b9b0");
    private static final UUID NETWORK = UUID.fromString("93d86005-8261-484e-a460-8107f637b9b0");
    private static final UUID NAME1 = UUID.fromString("93d86006-8261-484e-a460-8107f637b9b0");
    private static final UUID NAME2 = UUID.fromString("93d86007-8261-484e-a460-8107f637b9b0");
    private static final UUID IP1 = UUID.fromString("93d86008-8261-484e-a460-8107f637b9b0");
    private static final UUID IP2 = UUID.fromString("93d86009-8261-484e-a460-8107f637b9b0");
    private static final UUID IPMODE = UUID.fromString("93d8600a-8261-484e-a460-8107f637b9b0");
    private final Handler h=new Handler(Looper.getMainLooper());
    private SharedPreferences prefs;
    private BluetoothLeScanner scanner;
    private BluetoothGatt gatt;
    private BluetoothGattCharacteristic command, status, address, network, name1, name2, ip1Char, ip2Char, ipModeChar;
    private boolean scanning, pending, authorized;
    private volatile String message="Nie połączono";
    private volatile String ip="";
    private volatile String snapshot="{}";
    private volatile String wifi1="", wifi2="", ip1="", ip2="", ipMode1="dhcp", ipMode2="dhcp";
    private volatile int wifiPref=0, active=0, rssi=-127;
    private volatile boolean namesRead=false;
    private volatile boolean ready=false;
    private String pin="", pendingPin="";
    private final ArrayDeque<String> queued=new ArrayDeque<>();
    private int generation=0, stateReads=0, authRetries=0;
    private static final String NSD_TYPE="_sylmazg._tcp.";
    private NsdManager nsd;
    private NsdManager.DiscoveryListener discoveryListener;
    private int nsdEpoch=0;
    private boolean resolving=false;
    private volatile boolean discovering=false;
    private volatile String foundHost="", discoveryMessage="";
    private WebView web;

    @Override public void onCreate(Bundle b){
        super.onCreate(b);
        prefs=getSharedPreferences("pilot",Context.MODE_PRIVATE);
        if(!prefs.getBoolean("pin21",false))prefs.edit().putString("pin","12345678").putBoolean("pin21",true).apply();
        nsd=(NsdManager)getSystemService(Context.NSD_SERVICE);
        getWindow().setStatusBarColor(0xff111718);
        getWindow().setNavigationBarColor(0xff111718);
        web=new WebView(this);
        web.setBackgroundColor(0xff111718);
        web.getSettings().setJavaScriptEnabled(true);
        web.getSettings().setAllowFileAccess(false);
        web.getSettings().setAllowContentAccess(false);
        web.getSettings().setAllowFileAccessFromFileURLs(false);
        web.getSettings().setAllowUniversalAccessFromFileURLs(false);
        web.setWebViewClient(new WebViewClient(){
            @Override public boolean shouldOverrideUrlLoading(WebView w,WebResourceRequest r){return true;}
            @Override public boolean shouldOverrideUrlLoading(WebView w,String u){return true;}
        });
        web.addJavascriptInterface(new Bridge(),"Pilot");
        setContentView(web);web.loadUrl("file:///android_asset/index.html");
        h.postDelayed(pollTask,1200);
    }
    private final Runnable pollTask=new Runnable(){ public void run(){
        if(authorized&&!pending&&gatt!=null){if(!queued.isEmpty()){write(queued.removeFirst());}else read(status);}
        h.postDelayed(this,1200);
    }};
    @Override protected void onDestroy(){
        h.removeCallbacks(pollTask);stopWifiDiscovery();disconnect();if(web!=null){web.removeJavascriptInterface("Pilot");web.destroy();}super.onDestroy();
    }
    private static String error(String s){try{return new JSONObject().put("error",s).toString();}catch(Exception e){return "{}";}}
    private String http(String host,String cmd){
        host=host.trim().toLowerCase(Locale.ROOT);
        // Only a local IPv4 address or a local multicast-DNS hostname.
        boolean localName=host.matches("[a-z0-9][a-z0-9-]{0,62}\\.local");
        boolean localIp=host.matches("(10\\.\\d{1,3}\\.\\d{1,3}\\.\\d{1,3}|192\\.168\\.\\d{1,3}\\.\\d{1,3}|172\\.(1[6-9]|2[0-9]|3[01])\\.\\d{1,3}\\.\\d{1,3})");
        if(!localName&&!localIp)return error("Wpisz lokalny adres IP lub nazwę .local");
        if(cmd.length()>0&&!cmd.matches("[PMBSN][0-9]{1,3}"))return error("Nieprawidłowa komenda");
        HttpURLConnection conn=null;
        try{
            URL url=new URL("http://"+host+(cmd.isEmpty()?"/api/state":"/api/set"));
            conn=(HttpURLConnection)url.openConnection(Proxy.NO_PROXY);
            conn.setInstanceFollowRedirects(false);conn.setConnectTimeout(1800);conn.setReadTimeout(1800);
            if(!cmd.isEmpty()){
                byte[] body=("cmd="+cmd).getBytes(StandardCharsets.UTF_8);
                conn.setRequestMethod("POST");conn.setDoOutput(true);conn.setRequestProperty("X-Light-Control","1");conn.setRequestProperty("Content-Type","application/x-www-form-urlencoded");conn.setFixedLengthStreamingMode(body.length);
                try(OutputStream out=conn.getOutputStream()){out.write(body);}
            }
            if(conn.getResponseCode()!=200)return error("HTTP "+conn.getResponseCode());
            try(InputStream in=conn.getInputStream();ByteArrayOutputStream out=new ByteArrayOutputStream()){
                byte[] buf=new byte[512];int n;
                while((n=in.read(buf))!=-1){out.write(buf,0,n);if(out.size()>4096)return error("Nieprawidłowa odpowiedź");}
                JSONObject obj=new JSONObject(out.toString("UTF-8"));
                if(!obj.has("power")||!obj.has("mode"))return error("To nie jest sterownik Sylmazg");
                prefs.edit().putString("host",host).apply();
                return obj.toString();
            }
        }catch(Exception e){return error("Nie znaleziono ESP32. Sprawdź adres i sieć.");}
        finally{if(conn!=null)conn.disconnect();}
    }
    private void stopWifiDiscovery(){
        nsdEpoch++;discovering=false;resolving=false;
        if(nsd!=null&&discoveryListener!=null){
            try{nsd.stopServiceDiscovery(discoveryListener);}catch(Exception ignored){}
        }
        discoveryListener=null;
    }
    private void findWifi(){
        stopWifiDiscovery();foundHost="";discoveryMessage="Szukam sterownika w sieci lokalnej…";
        if(nsd==null){discoveryMessage="Wykrywanie sieci niedostępne. Wpisz IP.";return;}
        discovering=true;
        final int epoch=nsdEpoch;
        discoveryListener=new NsdManager.DiscoveryListener(){
            @Override public void onDiscoveryStarted(String type){}
            @Override public void onDiscoveryStopped(String type){}
            @Override public void onStartDiscoveryFailed(String type,int code){h.post(()->{
                if(epoch!=nsdEpoch)return;stopWifiDiscovery();discoveryMessage="Błąd wykrywania ("+code+"). Wpisz IP.";
            });}
            @Override public void onStopDiscoveryFailed(String type,int code){}
            @Override public void onServiceLost(NsdServiceInfo info){}
            @Override public void onServiceFound(NsdServiceInfo info){h.post(()->{
                if(epoch!=nsdEpoch||!discovering||resolving)return;
                resolving=true;
                try{nsd.resolveService(info,new NsdManager.ResolveListener(){
                    @Override public void onResolveFailed(NsdServiceInfo service,int code){h.post(()->{
                        if(epoch==nsdEpoch)resolving=false;
                    });}
                    @Override public void onServiceResolved(NsdServiceInfo service){h.post(()->{
                        if(epoch!=nsdEpoch)return;
                        resolving=false;
                        InetAddress addr=null;
                        if(Build.VERSION.SDK_INT>=34){
                            for(InetAddress candidate:service.getHostAddresses())if(candidate instanceof Inet4Address){addr=candidate;break;}
                        }else addr=service.getHost();
                        if(!(addr instanceof Inet4Address)||!addr.isSiteLocalAddress()||service.getPort()!=80)return;
                        foundHost=addr.getHostAddress();
                        discoveryMessage="Znaleziono Sylmazg Light";
                        stopWifiDiscovery();
                    });}
                });}catch(Exception e){resolving=false;}
            });}
        };
        try{nsd.discoverServices(NSD_TYPE,NsdManager.PROTOCOL_DNS_SD,discoveryListener);}
        catch(Exception e){stopWifiDiscovery();discoveryMessage="Wykrywanie niedostępne. Wpisz IP.";return;}
        h.postDelayed(()->{if(epoch==nsdEpoch&&discovering){stopWifiDiscovery();discoveryMessage="Nie znaleziono ESP32 w tej sieci. Spróbuj Bluetooth lub wpisz IP.";}},14000);
    }
    public class Bridge {
        @JavascriptInterface public String savedHost(){return prefs.getString("host","");}
        @JavascriptInterface public String savedSuggestions(){return prefs.getString("suggestions","[]");}
        @JavascriptInterface public String savedManualHost(){return prefs.getString("manualHost","");}
        @JavascriptInterface public void saveManualHost(String host){
            if(host!=null&&host.matches("[0-9.]{7,15}"))prefs.edit().putString("manualHost",host).apply();
        }
        @JavascriptInterface public void saveSuggestions(String json){
            if(json!=null&&json.length()<=2048&&!json.equals(prefs.getString("suggestions","[]")))prefs.edit().putString("suggestions",json).apply();
        }
        @JavascriptInterface public String savedPin(){return prefs.getString("pin","12345678");}
        @JavascriptInterface public String http(String host,String cmd){return MainActivity.this.http(host,cmd);}
        @JavascriptInterface public void discoverWifi(){h.post(()->findWifi());}
        @JavascriptInterface public void stopWifi(){h.post(()->stopWifiDiscovery());}
        @JavascriptInterface public String discoveryPoll(){
            try{return new JSONObject().put("host",foundHost).put("message",discoveryMessage).put("searching",discovering).toString();}
            catch(Exception e){return "{}";}
        }
        @JavascriptInterface public void connectBle(String code){h.post(()->startBle(code));}
        @JavascriptInterface public void stopBle(){h.post(()->{disconnect();message="Nie połączono";});}
        @JavascriptInterface public void bleCommand(String c){h.post(()->{if(!authorized||!c.matches("[PMBSN][0-9]{1,3}"))return;if(pending){if(queued.size()<32)queued.addLast(c);}else write(c);});}
        @JavascriptInterface public String blePoll(){
            try{
                JSONObject state=new JSONObject(snapshot);
                state.put("wifiPref",wifiPref).put("active",active).put("rssi",rssi).put("wifi1",wifi1).put("wifi2",wifi2).put("ip",ip.equals("none")?"":ip);
                if(ip1Char!=null&&ip2Char!=null&&namesRead)state.put("ip1",ip1).put("ip2",ip2).put("ipMode1",ipMode1).put("ipMode2",ipMode2);
                return new JSONObject().put("ready",ready).put("message",message).put("ip",ip).put("state",state).toString();
            }
            catch(Exception e){return "{}";}
        }
    }
    private String[] permissions(){
        if(Build.VERSION.SDK_INT>=31)return new String[]{Manifest.permission.BLUETOOTH_SCAN,Manifest.permission.BLUETOOTH_CONNECT};
        return new String[]{Manifest.permission.ACCESS_FINE_LOCATION};
    }
    private boolean allowed(){for(String p:permissions())if(checkSelfPermission(p)!=PackageManager.PERMISSION_GRANTED)return false;return true;}
    private void startBle(String code){
        if(!code.matches("[0-9]{8}")){message="Wpisz 8-cyfrowy kod ESP32";return;}
        if(!allowed()){pendingPin=code;message="Przyznaj dostęp do Bluetooth";requestPermissions(permissions(),100);return;}
        disconnect();pin=code;
        try{
            BluetoothAdapter adapter=((BluetoothManager)getSystemService(BLUETOOTH_SERVICE)).getAdapter();
            if(adapter==null){message="Brak Bluetooth";return;}
            if(!adapter.isEnabled()){message="Włącz Bluetooth";startActivityForResult(new Intent(BluetoothAdapter.ACTION_REQUEST_ENABLE),101);pendingPin=code;return;}
            scanner=adapter.getBluetoothLeScanner();
            if(scanner==null){message="Bluetooth niedostępny";return;}
            scanning=true;message="Szukam Sylmazg Light…";
            ScanFilter filter=new ScanFilter.Builder().setServiceUuid(new android.os.ParcelUuid(SERVICE)).build();
            scanner.startScan(Collections.singletonList(filter),new ScanSettings.Builder().setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build(),scanCallback);
            final int epoch=generation;
            h.postDelayed(()->{if(epoch==generation&&scanning){stopScan();message="Nie znaleziono ESP32. Zbliż telefon i spróbuj ponownie.";}},12000);
        }catch(Exception e){disconnect();message="Błąd Bluetooth: "+e.getClass().getSimpleName();}
    }
    @Override public void onRequestPermissionsResult(int r,String[] p,int[] g){super.onRequestPermissionsResult(r,p,g);if(r==100){if(allowed())startBle(pendingPin);else message="Brak zgody na Bluetooth";}}
    @Override protected void onActivityResult(int r,int c,Intent d){super.onActivityResult(r,c,d);if(r==101){if(c==RESULT_OK)startBle(pendingPin);else message="Bluetooth wyłączony";}}
    private final ScanCallback scanCallback=new ScanCallback(){
        @Override public void onScanResult(int type,ScanResult result){h.post(()->{
            if(!scanning)return;
            stopScan();message="Łączenie…";
            try{gatt=result.getDevice().connectGatt(MainActivity.this,false,callbacks,BluetoothDevice.TRANSPORT_LE);final int epoch=generation;h.postDelayed(()->{if(epoch==generation&&!ready&&gatt!=null){disconnect();message="Nie udało się połączyć. Sprawdź kod i spróbuj ponownie.";}},15000);}
            catch(Exception e){disconnect();message="Nie można połączyć";}
        });}
        @Override public void onScanFailed(int code){h.post(()->{stopScan();message="Błąd skanowania: "+code;});}
    };
    private void stopScan(){if(scanning&&scanner!=null)try{scanner.stopScan(scanCallback);}catch(Exception ignored){}scanning=false;scanner=null;}
    private void disconnect(){
        generation++;stopScan();BluetoothGatt old=gatt;gatt=null;
        if(old!=null){try{old.disconnect();}catch(Exception ignored){}try{old.close();}catch(Exception ignored){}}
        command=status=address=network=name1=name2=ip1Char=ip2Char=ipModeChar=null;ready=authorized=pending=false;queued.clear();stateReads=0;authRetries=0;ip="";snapshot="{}";wifi1=wifi2=ip1=ip2="";ipMode1=ipMode2="dhcp";wifiPref=active=0;rssi=-127;namesRead=false;
    }
    private int operation=0;
    private void guard(){
        final int epoch=generation, op=++operation;
        h.postDelayed(()->{if(epoch==generation&&op==operation&&pending){disconnect();message="Bluetooth nie odpowiada. Połącz ponownie.";}},6000);
    }
    private void write(String s){
        if(gatt==null||command==null)return;
        try{pending=true;command.setWriteType(BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT);command.setValue(s.getBytes(StandardCharsets.UTF_8));if(!gatt.writeCharacteristic(command))throw new IOException();guard();}
        catch(Exception e){disconnect();message="Błąd wysyłania Bluetooth";}
    }
    private void read(BluetoothGattCharacteristic characteristic){
        if(gatt==null||characteristic==null)return;
        try{pending=true;if(!gatt.readCharacteristic(characteristic))throw new IOException();guard();}
        catch(Exception e){disconnect();message="Błąd odczytu Bluetooth";}
    }
    private void received(BluetoothGatt link,BluetoothGattCharacteristic characteristic,byte[] value,int result){
        if(link!=gatt)return;
        pending=false;operation++;
        if(result!=BluetoothGatt.GATT_SUCCESS||value==null){disconnect();message="Błąd odpowiedzi Bluetooth";return;}
        String s=new String(value,StandardCharsets.UTF_8).trim();
        UUID id=characteristic.getUuid();
        if(id.equals(ADDRESS)){ip=s;if(network!=null)read(network);return;}
        if(id.equals(NETWORK)){
            try{String[] values=s.split(",");wifiPref=Integer.parseInt(values[0]);active=Integer.parseInt(values[1]);rssi=Integer.parseInt(values[2]);}
            catch(Exception e){wifiPref=active=0;rssi=-127;}
            if(!namesRead&&name1!=null)read(name1);else if(ip1Char!=null)read(ip1Char);
            return;
        }
        if(id.equals(NAME1)){wifi1=s.equals("-")?"":s;if(name2!=null)read(name2);return;}
        if(id.equals(NAME2)){wifi2=s.equals("-")?"":s;namesRead=true;if(ip1Char!=null)read(ip1Char);return;}
        if(id.equals(IP1)){ip1=s.equals("-")||s.equals("locked")?"":s;if(ip2Char!=null)read(ip2Char);return;}
        if(id.equals(IP2)){ip2=s.equals("-")||s.equals("locked")?"":s;if(ipModeChar!=null)read(ipModeChar);return;}
        if(id.equals(IPMODE)){String[] v=s.split(",");if(v.length==2){ipMode1="1".equals(v[0])?"static":"dhcp";ipMode2="1".equals(v[1])?"static":"dhcp";}return;}
        try{
            String[] v=s.split(",");if(v.length!=5)throw new IOException();
            boolean first=!authorized;
            if(!"1".equals(v[4])){
                if(first&&authRetries++<8){retryStatus();return;}
                disconnect();message="Nieprawidłowy kod dostępu. Sprawdź kod przez USB: info.";return;
            }
            snapshot=new JSONObject().put("power",Integer.parseInt(v[0])).put("mode",Integer.parseInt(v[1])).put("brightness",Integer.parseInt(v[2])).put("speed",Integer.parseInt(v[3])).toString();
            authorized=ready=true;message="Połączono";
            if(first){prefs.edit().putString("pin",pin).apply();read(address);}
            else if(!queued.isEmpty()){write(queued.removeFirst());}
            else if(++stateReads%3==0)read(address);
        }catch(Exception e){
            if(!authorized&&authRetries++<8){retryStatus();return;}
            disconnect();message="Nieprawidłowa odpowiedź ESP32 ("+value.length+" B). Wgraj aktualne firmware v2.2.";
        }
    }
    private void retryStatus(){
        int epoch=generation;pending=true;
        h.postDelayed(()->{if(epoch==generation&&gatt!=null){pending=false;read(status);}},250);
    }
    private void discover(BluetoothGatt g){try{if(!g.discoverServices())throw new IOException();}catch(Exception e){disconnect();message="Błąd usług BLE";}}
    private final BluetoothGattCallback callbacks=new BluetoothGattCallback(){
        @Override public void onConnectionStateChange(BluetoothGatt g,int s,int newState){h.post(()->{
            if(g!=gatt)return;
            if(s==BluetoothGatt.GATT_SUCCESS&&newState==BluetoothProfile.STATE_CONNECTED){message="Odczyt usług…";try{if(!g.requestMtu(185))discover(g);}catch(Exception e){discover(g);}}
            else if(newState==BluetoothProfile.STATE_DISCONNECTED||s!=BluetoothGatt.GATT_SUCCESS){disconnect();message="Rozłączono Bluetooth";}
        });}
        @Override public void onMtuChanged(BluetoothGatt g,int mtu,int s){h.post(()->{if(g==gatt)discover(g);});}
        @Override public void onServicesDiscovered(BluetoothGatt g,int s){h.post(()->{
            if(g!=gatt)return;
            BluetoothGattService svc=g.getService(SERVICE);
            if(s!=BluetoothGatt.GATT_SUCCESS||svc==null){disconnect();message="Nie znaleziono usługi Sylmazg";return;}
            command=svc.getCharacteristic(COMMAND);status=svc.getCharacteristic(STATUS);address=svc.getCharacteristic(ADDRESS);network=svc.getCharacteristic(NETWORK);name1=svc.getCharacteristic(NAME1);name2=svc.getCharacteristic(NAME2);ip1Char=svc.getCharacteristic(IP1);ip2Char=svc.getCharacteristic(IP2);ipModeChar=svc.getCharacteristic(IPMODE);
            if(command==null||status==null||address==null){disconnect();message="Niezgodna wersja firmware";return;}
            write("K"+pin);
        });}
        @Override public void onCharacteristicWrite(BluetoothGatt g,BluetoothGattCharacteristic c,int s){h.post(()->{
            if(g!=gatt)return;pending=false;operation++;
            if(s!=BluetoothGatt.GATT_SUCCESS){disconnect();message="Komenda odrzucona";return;}
            int epoch=generation;pending=true;h.postDelayed(()->{if(epoch==generation&&g==gatt){pending=false;read(status);}},180);
        });}
        @Override public void onCharacteristicRead(BluetoothGatt g,BluetoothGattCharacteristic c,int s){byte[] v=c.getValue();byte[] copy=v==null?null:v.clone();h.post(()->received(g,c,copy,s));}
        @Override public void onCharacteristicRead(BluetoothGatt g,BluetoothGattCharacteristic c,byte[] v,int s){byte[] copy=v==null?null:v.clone();h.post(()->received(g,c,copy,s));}
    };
}
