#pragma once
#include <Arduino.h>
static const char WEB_UI[] PROGMEM=R"SLHTML(<!doctype html><html lang="pl"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>Sylmazg Light</title>
<style>
:root{color-scheme:dark;--bg:#111718;--surface:#1a2224;--accent:#c8f083;--muted:#a3b2b1;--border:#374246}*{box-sizing:border-box}body{margin:0;background:var(--bg);color:#edf4ef;font:16px system-ui,sans-serif}main{max-width:530px;margin:auto;padding:26px 18px 36px}h1{font-size:30px;margin:0 0 7px;letter-spacing:-1px}h2{font-size:16px;margin:0 0 15px}p{line-height:1.5;color:var(--muted);margin:7px 0}section{border:1px solid var(--border);background:var(--surface);padding:17px;border-radius:20px;margin-top:16px}.row{display:flex;align-items:center;gap:12px;flex-wrap:wrap}.spread{justify-content:space-between}.status{font-size:14px;color:var(--muted);overflow-wrap:anywhere}.indicator{width:12px;height:12px;background:#81908e;border-radius:50%;display:inline-block;margin-right:8px}.indicator.live{background:var(--accent);box-shadow:0 0 12px #c8f08655}button,input{font:inherit}button{border:1px solid var(--border);background:#263033;color:#eaf1ec;cursor:pointer;border-radius:13px;padding:12px 14px;min-height:44px}button:active{transform:scale(.98)}button.selected{background:var(--accent);color:#203216;border-color:var(--accent);font-weight:650}button:disabled,input:disabled{opacity:.42;cursor:default}.power{flex:1;font-size:19px;padding:16px 8px}#modes{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:9px}#modes button{text-align:left;min-height:54px}.range{width:100%;accent-color:var(--accent);margin:13px 0 0}label{font-size:14px;color:var(--muted)}input[type=text],input[type=password]{width:100%;background:#111718;color:#f0f3f0;border:1px solid var(--border);border-radius:11px;padding:12px;margin:6px 0 10px}a{color:var(--accent)}.small{font-size:13px}.hidden{display:none!important}.connection button{flex:1}.suggestion{width:100%;margin-bottom:7px;text-align:left;overflow-wrap:anywhere;display:block}.suggestion b{display:block;color:#edf4ef;font-size:17px}.suggestion small{display:block;color:var(--muted);margin-top:4px}
</style></head><body><main>
<h1>Sylmazg Light</h1><div class="status"><span class="indicator" id="dot"></span><span id="status">Łączenie…</span></div>
<section id="native" class="hidden"><h2>Połączenie</h2><div class="row connection"><button id="wifi" class="selected">Wi-Fi</button><button id="ble">Bluetooth</button></div><div id="wifiOptions" style="margin-top:14px"><label for="host">Adres ESP32 w sieci</label><input id="host" type="text" placeholder="sylmazg-light.local"><div class="row"><button id="findWifi">Szukaj w sieci</button><button id="connectWifi">Połącz z adresem IP</button></div></div><div id="bleOptions" class="hidden" style="margin-top:14px"><label for="pin">Kod z monitora USB (8 cyfr)</label><input id="pin" type="password" maxlength="8" inputmode="numeric" placeholder="Kod dostępu"><div class="row"><button id="connectBle">Znajdź i połącz</button><button id="showPin" type="button">Pokaż kod</button></div><p class="small">Kod można sprawdzić w monitorze USB poleceniem info.</p><p class="small" id="bleip"></p></div></section>
<section id="networkPanel"><h2>Sieć sterownika</h2><p id="actualNet" style="color:#edf4ef">Brak danych</p><p id="signal" class="small"></p><p id="diag" class="small"></p><div class="row connection" style="margin-top:13px"><button data-cmd="N0" id="netAuto">Auto</button><button data-cmd="N1" id="net1">Sieć 1</button><button data-cmd="N2" id="net2">Sieć 2</button></div><p id="switchHint" class="small">Auto wybiera silniejszy router przy łączeniu. Każdy router może mieć własny adres IP.</p><div style="margin-top:16px"><h2>Proponowane adresy IP</h2><div id="suggestions"></div><p id="ipHint" class="small">Adres DHCP pozostaje stały tylko przy rezerwacji w routerze. Opcjonalne IP statyczne ustawisz przez USB.</p></div></section>
<section><div class="row spread"><h2>Zasilanie</h2><span id="powerLabel" class="status">—</span></div><div class="row"><button id="on" class="power" data-cmd="P1">Włącz</button><button id="off" class="power" data-cmd="P0">Wyłącz</button></div></section>
<section><h2>Efekt świetlny</h2><div id="modes"></div></section>
<section><div class="row spread"><label for="brightness">Jasność</label><strong id="bv">100%</strong></div><input id="brightness" class="range" type="range" min="5" max="100" value="100"><div class="row spread" style="margin-top:20px"><label for="speed">Szybkość efektu</label><strong id="sv">50%</strong></div><input id="speed" class="range" type="range" min="1" max="100" value="50"></section>
<p id="setupLink" class="small" style="margin-top:20px"><a href="/setup">Konfiguracja routerów</a> (tylko przez sieć konfiguracyjną ESP32)</p>
</main><script>
const $=id=>document.getElementById(id);
const modes=['Stałe','Płynne pulsowanie','Fala','Sekwencja','Naprzemienne rozjaśnianie','Miganie','Wyraźne migotanie','Kombinacja','Naprzemienne miganie','Grupa A','Grupa B'];
const native=typeof Pilot!=='undefined';let transport='wifi', busy=false, ready=false, wifiActive=false, drag=false, queuedCommands=[];let lastNetwork={};let appliedHost='',nextDiscoveryAt=0;let savedSuggestions=[],renderedSuggestions='';
const mb=modes.map((name,i)=>{const b=document.createElement('button');b.textContent=name;b.dataset.cmd='M'+i;$('modes').appendChild(b);return b;});
function status(t,ok=false){$('status').textContent=t;$('dot').classList.toggle('live',ok);ready=ok;if(!ok&&lastNetwork.active)$('actualNet').textContent='Ostatnia dostępna sieć: '+(lastNetwork.ssid||(Number(lastNetwork.active)===1?lastNetwork.wifi1:lastNetwork.wifi2)||'—');document.querySelectorAll('[data-cmd],.range').forEach(x=>x.disabled=!ok);$('net1').disabled=!ok||!lastNetwork.wifi1;$('net2').disabled=!ok||!lastNetwork.wifi2;}
function validLocalIP(x){return typeof x==='string'&&/^(10\.\d{1,3}\.\d{1,3}\.\d{1,3}|192\.168\.\d{1,3}\.\d{1,3}|172\.(1[6-9]|2[0-9]|3[01])\.\d{1,3}\.\d{1,3})$/.test(x)&&x.split('.').every(n=>Number(n)>=0&&Number(n)<=255);}
function connectHost(ip){
 if(!native||!validLocalIP(ip))return;
 if(transport!=='wifi')select('wifi');appliedHost=parse(Pilot.discoveryPoll()).host||'';Pilot.stopWifi();
 $('host').value=ip;wifiActive=true;nextDiscoveryAt=Date.now()+18000;status('Łączenie z '+ip+'…');request();
}
function renderSuggestions(){
 let rows=savedSuggestions.filter(x=>validLocalIP(x.ip)).slice(0,4);
 if(native){const last=Pilot.savedHost(),manual=Pilot.savedManualHost();if(validLocalIP(last)&&!rows.some(x=>x.ip===last))rows.push({ip:last,name:'Ostatnie połączenie',mode:''});if(validLocalIP(manual)&&!rows.some(x=>x.ip===manual))rows.push({ip:manual,name:'Wpisany ręcznie – do sprawdzenia',mode:''});}
 const key=JSON.stringify(rows);
 if(key===renderedSuggestions)return;renderedSuggestions=key;
 $('suggestions').replaceChildren();
 if(!rows.length){const p=document.createElement('p');p.className='small';p.textContent='Adresy pojawią się po pierwszym odczycie z urządzenia przez Wi-Fi lub Bluetooth.';$('suggestions').appendChild(p);return;}
 rows.forEach(x=>{
   const el=document.createElement(native?'button':'div');el.className='suggestion';const title=document.createElement('b');title.textContent=x.ip;
   const sub=document.createElement('small');sub.textContent=x.name+(x.mode==='static'?' · statyczny':x.mode==='dhcp'?' · DHCP / rezerwacja':'');
   el.append(title,sub);if(native)el.onclick=()=>connectHost(x.ip);$('suggestions').appendChild(el);
 });
}
function rememberSuggestions(s){
 const rows=[];
 for(let i=1;i<=2;i++){
   let previous=savedSuggestions.find(x=>x.slot===i);let ip=s['ip'+i],name=s['wifi'+i]||(previous&&previous.name)||'Sieć '+i,mode=s['ipMode'+i]||(previous&&previous.mode)||'';
   if(!validLocalIP(ip)&&Number(s.active)===i&&validLocalIP(s.ip))ip=s.ip;
   if(!validLocalIP(ip)){
     if(previous&&previous.name===name&&validLocalIP(previous.ip))ip=previous.ip;
   }
   if(validLocalIP(ip))rows.push({ip,name,mode,slot:i});
 }
 if(rows.length){
   // During a BLE read sequence some names/addresses have not yet arrived; retain known data.
   savedSuggestions=rows;
   if(native)Pilot.saveSuggestions(JSON.stringify(savedSuggestions));
 }
 renderSuggestions();
}
function network(s){
 if(typeof s.wifiPref==='undefined')return;
 lastNetwork=s;rememberSuggestions(s);
 const active=Number(s.active)||0;
 const name=s.ssid||(active===1?s.wifi1:active===2?s.wifi2:'');
 $('actualNet').textContent=name?'Połączono: '+name:'Brak połączenia z routerem';
 $('signal').textContent=active&&Number(s.rssi)>-127?'Sygnał: '+s.rssi+' dBm'+(s.ip?' · '+s.ip:''):s.ip?'IP: '+s.ip:'';
 $('diag').textContent=typeof s.disconnects!=='undefined'?'Rozłączenia: '+s.disconnects+' · BLE: '+(Number(s.ble)?'gotowy':'oczekuje / wyłączony')+(Number(s.lastReason)?' · Ostatni kod Wi-Fi: '+s.lastReason:''):'';
 $('net1').textContent=s.wifi1||'Sieć 1';$('net2').textContent=s.wifi2||'Sieć 2';
 ['netAuto','net1','net2'].forEach((id,i)=>$(id).classList.toggle('selected',Number(s.wifiPref)===i));
}
function apply(s){if(!s||typeof s.power==='undefined')return;network(s);const on=Number(s.power)===1;$('powerLabel').textContent=on?'Włączone':'Wyłączone';$('on').classList.toggle('selected',on);$('off').classList.toggle('selected',!on);mb.forEach((b,i)=>b.classList.toggle('selected',i===Number(s.mode)));if(!drag){$('brightness').value=s.brightness;$('bv').textContent=s.brightness+'%';$('speed').value=s.speed;$('sv').textContent=s.speed+'%';}}
function parse(s){try{return JSON.parse(s)}catch(e){return {error:'Brak odpowiedzi'}}}
function findWifi(trySaved=false){
 if(!native)return;
 appliedHost='';nextDiscoveryAt=Date.now()+18000;
 wifiActive=trySaved&&!!$('host').value.trim();
 Pilot.discoverWifi();if(!wifiActive)status('Szukam sterownika w sieci lokalnej…');
}
function discoveryTick(){
 if(!native||transport!=='wifi')return;
 const d=parse(Pilot.discoveryPoll());
 if(d.host&&d.host!==appliedHost){appliedHost=d.host;$('host').value=d.host;wifiActive=true;}
 else if(!wifiActive&&d.message){status(d.message);if(!d.searching&&Date.now()>=nextDiscoveryAt)findWifi(false);}
}
function select(t){transport=t;wifiActive=false;queuedCommands=[];status('Wybierz połączenie');$('wifi').classList.toggle('selected',t==='wifi');$('ble').classList.toggle('selected',t==='ble');$('wifiOptions').classList.toggle('hidden',t!=='wifi');$('bleOptions').classList.toggle('hidden',t!=='ble');if(t==='wifi'){Pilot.stopBle();findWifi(true);}else Pilot.stopWifi();}
async function request(cmd){if(busy){if(cmd&&queuedCommands.length<32)queuedCommands.push(cmd);return;}busy=true;try{let state;
 if(native&&transport==='ble'){if(cmd)Pilot.bleCommand(cmd);let data=parse(Pilot.blePoll());$('bleip').textContent=data.ip&&data.ip!=='none'?'Adres Wi-Fi urządzenia: '+data.ip:'';if(data.ready&&data.ip&&/^\d+\.\d+\.\d+\.\d+$/.test(data.ip))$('host').value=data.ip;if(data.ready){apply(data.state);status('Połączono · Bluetooth',true);}else status(data.message||'Łączenie Bluetooth…');return;}
 if(native){if(!wifiActive)return;state=parse(Pilot.http($('host').value.trim(),cmd||''));if(state.error)throw Error(state.error);}
 else{const response=await fetch(cmd?'/api/set':'/api/state',cmd?{method:'POST',headers:{'X-Light-Control':'1','Content-Type':'application/x-www-form-urlencoded'},body:'cmd='+encodeURIComponent(cmd)}:{cache:'no-store'});if(!response.ok)throw Error('HTTP '+response.status);state=await response.json();}
 apply(state);status('Połączono · Wi-Fi',true);
 }catch(e){
 status('Brak połączenia: '+e.message);
 if(native&&transport==='wifi'&&Date.now()>=nextDiscoveryAt)findWifi(true);
 }finally{busy=false;if(queuedCommands.length){request(queuedCommands.shift());}}}
document.querySelectorAll('[data-cmd]').forEach(x=>x.onclick=()=>{
 const cmd=x.dataset.cmd;if(cmd.startsWith('N')){
   $('switchHint').textContent='Zmiana sieci może przerwać dostęp Wi-Fi. Jeśli adres się zmieni, odczytaj go przez Bluetooth lub USB.';
   if(transport==='wifi'&&!confirm('Przełączyć router? Połączenie może chwilowo zniknąć.'))return;
 }
 request(cmd);
});
[['brightness','bv','B'],['speed','sv','S']].forEach(([id,label,p])=>{$(id).oninput=()=>{drag=true;$(label).textContent=$(id).value+'%';};$(id).onchange=()=>{drag=false;request(p+$(id).value);};$(id).onblur=()=>{drag=false;};});
status('Łączenie…');if(native){try{let initial=parse(Pilot.savedSuggestions());if(Array.isArray(initial))savedSuggestions=initial;}catch(e){}renderSuggestions();$('native').classList.remove('hidden');$('setupLink').classList.add('hidden');$('host').value=Pilot.savedHost()||Pilot.savedManualHost()||'';$('pin').value=Pilot.savedPin();$('wifi').onclick=()=>select('wifi');$('ble').onclick=()=>select('ble');$('findWifi').onclick=()=>findWifi(false);$('connectWifi').onclick=()=>{let entered=$('host').value.trim();if(validLocalIP(entered)){Pilot.saveManualHost(entered);renderSuggestions();}appliedHost=parse(Pilot.discoveryPoll()).host||'';Pilot.stopWifi();wifiActive=true;nextDiscoveryAt=Date.now()+18000;status('Łączenie z Wi-Fi…');request();};$('connectBle').onclick=()=>{status('Skanowanie Bluetooth…');Pilot.connectBle($('pin').value.trim());};$('showPin').onclick=()=>{const show=$('pin').type==='password';$('pin').type=show?'text':'password';$('showPin').textContent=show?'Ukryj kod':'Pokaż kod';};findWifi(true);}else{renderSuggestions();request();}
setInterval(()=>{discoveryTick();if(!drag)request();},1500);
</script></body></html>
)SLHTML";
static const char SETUP_UI[] PROGMEM=R"SLHTML(<!doctype html><html lang="pl"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>Konfiguracja Wi-Fi</title><style>body{background:#111718;color:#f0f4ee;font:16px system-ui;margin:auto;max-width:500px;padding:26px 18px}fieldset{border:1px solid #53615c;border-radius:14px;margin:18px 0;padding:16px}label{display:block;color:#aab8b3;margin-bottom:6px}input{width:100%;box-sizing:border-box;border:1px solid #53615c;border-radius:10px;padding:12px;background:#202927;color:#fff;font:inherit;margin-bottom:16px}button{background:#c8f083;border:0;border-radius:12px;color:#213216;padding:14px;width:100%;font:bold 16px system-ui}a{color:#c8f083}</style><h1>Konfiguracja Wi-Fi</h1><p>ESP32 obsługuje sieci 2,4 GHz. W trybie automatycznym ESP32 wybiera silniejszą z zapisanych sieci przy starcie i po utracie połączenia. Z panelu można wybrać konkretny router.</p><form method="post" action="/setup"><fieldset><legend>Sieć 1</legend><label>Nazwa (SSID)</label><input name="ssid0" maxlength="32" placeholder="Nazwa routera 2,4 GHz"><label>Hasło tej sieci 2,4 GHz</label><input name="pass0" type="password" maxlength="63" autocomplete="new-password"></fieldset><fieldset><legend>Sieć 2</legend><label>Nazwa (SSID)</label><input name="ssid1" maxlength="32" placeholder="Nazwa drugiego routera"><label>Hasło tej sieci 2,4 GHz</label><input name="pass1" type="password" maxlength="63" autocomplete="new-password"></fieldset><p>Jeśli chcesz użyć tylko jednej sieci, wyczyść nazwę drugiej. Zapis zastępuje oba ustawienia.</p><button>Zapisz i połącz</button></form><p><a href="/">Wróć do sterowania</a></p></html>
)SLHTML";
