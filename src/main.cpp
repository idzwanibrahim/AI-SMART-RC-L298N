#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include <Preferences.h>
#include <WiFi.h>
#include "local_config.h"
#include "Config.h"
#include "MotorControl.h"
#include "Safety.h"

AsyncWebServer server(80);
Safety wifiSafety(&server);
Preferences preferences;

String savedSsid;
String savedPassword;
String carName = "AI-SMART-RC";
bool setupMode = false;
volatile bool provisioningInProgress = false;
volatile bool provisioningFailed = false;
volatile bool provisionStartPending = false;
unsigned long provisionRequestedAt = 0;
unsigned long provisionStartedAt = 0;
const char setupAPPassword[] = SETUP_AP_PASSWORD;
const char APP_VERSION[] = "1.0.0";

const char setupPage[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>RC Setup</title>
<style>
body{margin:0;padding:24px;background:#111;color:#fff;font-family:Arial,sans-serif}
main{max-width:420px;margin:auto}label{display:block;margin:18px 0 6px}
input{box-sizing:border-box;width:100%;padding:12px;border:1px solid #555;border-radius:6px}
button{margin-top:22px;padding:12px 18px;border:0;border-radius:6px;background:#4caf50;color:#fff;font-size:16px}
.hint{color:#bbb;font-size:14px}
.notice{margin:18px 0;padding:12px;background:#263238;border-left:4px solid #4caf50;border-radius:4px}
#result{margin-top:24px;padding:16px;background:#222;border-radius:8px;overflow-wrap:anywhere}
.footer{margin-top:24px;padding-top:12px;border-top:1px solid #333;color:#888;font-size:12px;text-align:center}
</style>
</head>
<body><main>
<h1>Set up {{CAR_NAME}}</h1>
<p class="notice">After setup, connect your phone to the same Wi-Fi network as the RC car. Then open the IP address shown below to use the controls.</p>
<form id="setup-form">
<label for="carName">Car name</label>
<input id="carName" name="carName" maxlength="32" value="{{CAR_NAME}}" required>
<label for="ssid">Wi-Fi network name</label>
<input id="ssid" name="ssid" maxlength="32" value="{{SSID}}" required>
<label for="password">Wi-Fi password</label>
<input id="password" name="password" type="password" maxlength="63" autocomplete="new-password">
<p class="hint">Leave blank to keep the current password for the same network, or for an open network.</p>
<button type="submit">Save and connect</button>
</form>
<section id="result" hidden></section>
<footer class="footer">AI-SMART-RC v{{APP_VERSION}} &middot; By Idzwan Ibrahim</footer>
<script>
const setupForm=document.getElementById('setup-form');
const result=document.getElementById('result');
function showConnection(data){
    result.hidden=false;
    result.replaceChildren();
    const heading=document.createElement('h2');
    const address=document.createElement('p');
    const mac=document.createElement('p');
    const instruction=document.createElement('p');
    const link=document.createElement('a');
    heading.textContent=data.state==='connected'?'Connected to Wi-Fi':'Wi-Fi setup';
    address.textContent=data.state==='connected'?'Router-assigned IP: '+data.ip:'Connecting to your router...';
    result.append(heading,address);
    if(data.state==='connected'){
        mac.textContent='Wi-Fi MAC: '+data.mac;
        instruction.textContent='Switch your phone to the same Wi-Fi network, then open the address below.';
        link.href='http://'+data.ip+'/';
        link.textContent='http://'+data.ip+'/';
        result.append(mac,instruction,link);
    }else if(data.state==='failed'){
        address.textContent='Could not connect. Check the Wi-Fi name and password, then try again.';
    }
}
async function pollConnection(){
    try{
        const response=await fetch('/status',{cache:'no-store'});
        const data=await response.json();
        if(data.state==='disconnected')return;
        showConnection(data);
        if(data.state==='connecting')setTimeout(pollConnection,1000);
    }catch{
        setTimeout(pollConnection,1500);
    }
}
setupForm.addEventListener('submit',async event=>{
    event.preventDefault();
    result.hidden=false;
    result.textContent='Saving settings and connecting...';
    try{
        const response=await fetch('/save',{
            method:'POST',
            body:new URLSearchParams(new FormData(setupForm))
        });
        if(!response.ok)throw new Error('Settings could not be saved');
        pollConnection();
    }catch(error){
        result.textContent=error.message;
    }
});
window.addEventListener('load',pollConnection);
</script>
</main></body>
</html>
)rawliteral";

String escapeHtml(const String& value) {
    String escaped;
    escaped.reserve(value.length());
    for (size_t i = 0; i < value.length(); ++i) {
        switch (value[i]) {
            case '&': escaped += F("&amp;"); break;
            case '<': escaped += F("&lt;"); break;
            case '>': escaped += F("&gt;"); break;
            case '"': escaped += F("&quot;"); break;
            case '\'': escaped += F("&#39;"); break;
            default: escaped += value[i]; break;
        }
    }
    return escaped;
}

bool startSetupAccessPoint(bool concurrent = false) {
    setupMode = true;
    WiFi.mode(concurrent ? WIFI_AP_STA : WIFI_AP);
    IPAddress apIp(192, 168, 1, 1);
    IPAddress subnet(255, 255, 255, 0);
    if (!WiFi.softAPConfig(apIp, apIp, subnet)) {
        Serial.println("Failed to configure setup access point address");
        return false;
    }
    if (!WiFi.softAP("AI-SMART-RC-Setup", setupAPPassword)) {
        Serial.println("Failed to start setup access point");
        return false;
    }

    Serial.println("Setup access point started");
    Serial.println("Connect to: AI-SMART-RC-Setup");
    Serial.println("Open http://192.168.1.1");
    return true;
}

void sendSetupPage(AsyncWebServerRequest* request) {
    String page = FPSTR(setupPage);
    page.replace("{{CAR_NAME}}", escapeHtml(carName));
    page.replace("{{SSID}}", escapeHtml(savedSsid));
    page.replace("{{APP_VERSION}}", APP_VERSION);
    request->send(200, "text/html", page);
}

void setup() {
    Serial.begin(115200);

    Serial.println("\nESP32-S3 Dual Joystick Starting...");

    if (!preferences.begin("rc-config", false)) {
        Serial.println("Failed to open saved configuration");
        while (true) {
            delay(1000);
        }
    }
    savedSsid = preferences.getString("ssid", "");
    savedPassword = preferences.getString("password", "");
    carName = preferences.getString("carName", "AI-SMART-RC");

    bool connected = false;
    if (!savedSsid.isEmpty()) {
        WiFi.mode(WIFI_STA);
        String hostname = carName;
        hostname.replace(" ", "-");
        WiFi.setHostname(hostname.c_str());
        WiFi.begin(savedSsid.c_str(), savedPassword.c_str());
        Serial.print("Connecting to saved Wi-Fi");
        unsigned long connectStartedAt = millis();
        while (WiFi.status() != WL_CONNECTED &&
               millis() - connectStartedAt < 20000) {
            delay(300);
            Serial.print(".");
        }
        connected = WiFi.status() == WL_CONNECTED;
    }
    if (connected) {
        Serial.println();
        Serial.print("Connected. IP: ");
        Serial.println(WiFi.localIP());
        Serial.print("Wi-Fi MAC: ");
        Serial.println(WiFi.macAddress());
    } else if (!startSetupAccessPoint()) {
        while (true) {
            delay(1000);
        }
    }

    // init motors
    initMotors();

    server.on("/setup", HTTP_GET, [](AsyncWebServerRequest* request) {
        sendSetupPage(request);
    });

    server.on("/status", HTTP_GET, [](AsyncWebServerRequest* request) {
        String status = "{\"state\":\"";
        if (provisioningFailed) {
            status += "failed";
        } else if (provisioningInProgress) {
            status += "connecting";
        } else if (WiFi.status() == WL_CONNECTED) {
            status += "connected";
        } else {
            status += "disconnected";
        }
        status += "\"";
        if (WiFi.status() == WL_CONNECTED) {
            status += ",\"ip\":\"";
            status += WiFi.localIP().toString();
            status += "\",\"mac\":\"";
            status += WiFi.macAddress();
            status += "\"";
        }
        status += "}";
        request->send(200, "application/json", status);
    });

    server.on("/save", HTTP_POST, [](AsyncWebServerRequest* request) {
        if (provisioningInProgress || provisionStartPending) {
            request->send(409, "text/plain", "Wi-Fi connection is already in progress");
            return;
        }
        if (!request->hasParam("ssid", true) ||
            !request->hasParam("password", true) ||
            !request->hasParam("carName", true)) {
            request->send(400, "text/plain", "Missing setup fields");
            return;
        }

        String newSsid = request->getParam("ssid", true)->value();
        String newPassword = request->getParam("password", true)->value();
        String newCarName = request->getParam("carName", true)->value();
        if (newSsid.isEmpty() || newSsid.length() > 32 ||
            newCarName.isEmpty() || newCarName.length() > 32 ||
            newPassword.length() > 63 ||
            (!newPassword.isEmpty() && newPassword.length() < 8)) {
            request->send(400, "text/plain", "Invalid setup values");
            return;
        }
        if (newPassword.isEmpty() && newSsid == savedSsid) {
            newPassword = savedPassword;
        }

        preferences.putString("ssid", newSsid);
        preferences.putString("password", newPassword);
        preferences.putString("carName", newCarName);
        if (!preferences.isKey("ssid") ||
            !preferences.isKey("password") ||
            !preferences.isKey("carName") ||
            preferences.getString("ssid", "") != newSsid ||
            preferences.getString("password", "") != newPassword ||
            preferences.getString("carName", "") != newCarName) {
            request->send(500, "text/plain", "Could not save setup values");
            return;
        }

        savedSsid = newSsid;
        savedPassword = newPassword;
        carName = newCarName;
        provisioningFailed = false;
        provisioningInProgress = true;
        provisionRequestedAt = millis();
        provisionStartPending = true;
        request->send(202, "text/plain", "Settings saved. Connecting to Wi-Fi.");
    });

    // /move endpoint
    server.on("/move", HTTP_GET, [](AsyncWebServerRequest* request){
        if (setupMode) {
            request->send(503, "text/plain", "Complete Wi-Fi setup first");
            return;
        }
        if(request->hasParam("throttle") && request->hasParam("steering")) {
            int thr = request->getParam("throttle")->value().toInt();
            int str = request->getParam("steering")->value().toInt();
            thr = constrain(thr,-50,50);
            str = constrain(str,-50,50);
            desiredThrottle = thr;
            desiredSteering = str;
            if (request->hasParam("crawler")) {
                crawlerMode = request->getParam("crawler")->value() == "1";
            }
            request->send(200,"text/plain","OK");  // use send(), not send_P()
        } else {
            request->send(400,"text/plain","Missing parameters");
        }
    });

    // root page: joystick interface
    server.on("/", HTTP_GET, [](AsyncWebServerRequest* request){
        if (setupMode) {
            sendSetupPage(request);
            return;
        }
        String page = R"rawliteral(
<!DOCTYPE html>
<html>
<head><meta name="viewport" content="width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no, viewport-fit=cover">
<title>{{CAR_NAME}} - RC Joysticks</title>
<style>
html,body{margin:0;padding:0;width:100%;height:100%;overflow:hidden;background:#111;color:#fff;font-family:Arial;touch-action:none;overscroll-behavior:none;}
.joystick{width:26vw;height:26vw;background:rgba(255,255,255,0.08);border-radius:50%;position:absolute;display:flex;align-items:center;justify-content:center;}
#joystick-left{bottom:4%;left:4%;}#joystick-right{bottom:4%;right:4%;}
.stick{width:42%;height:42%;background:rgba(76,175,80,0.95);border-radius:50%;position:absolute;transform:translate(-50%,-50%);left:50%;top:50%;}
#crawler-toggle{position:absolute;left:50%;bottom:calc(4% + 13vw);transform:translate(-50%,50%);padding:8px 10px;border:0;border-radius:8px;background:#444;color:#fff;font-size:14px;white-space:nowrap;}
#crawler-toggle.active{background:#d98200;}
#resync-btn{position:absolute;top:3%;left:4%;z-index:10;padding:9px 12px;border:0;border-radius:6px;background:#333;color:#fff;}
#dbg{position:absolute;top:12%;left:50%;transform:translateX(-50%);font-size:14px;white-space:nowrap;}
#connection-status{position:absolute;top:17%;left:50%;transform:translateX(-50%);font-size:13px;color:#bbb;white-space:nowrap;}
#car-title{position:absolute;top:4%;left:50%;transform:translateX(-50%);font-size:18px;white-space:nowrap;}
#app-footer{position:absolute;bottom:1%;left:50%;transform:translateX(-50%);z-index:5;color:#888;font-size:10px;white-space:nowrap;pointer-events:none;}
#settings-menu{position:absolute;top:3%;right:4%;z-index:10;}
#settings-menu summary{list-style:none;cursor:pointer;padding:9px 12px;border-radius:6px;background:#333;color:#fff;}
#settings-menu summary::-webkit-details-marker{display:none;}
#settings-menu nav{margin-top:6px;padding:8px;background:#333;border-radius:6px;}
#settings-menu a{color:#fff;text-decoration:none;white-space:nowrap;}
#orientation-overlay{display:none;position:fixed;inset:0;z-index:1000;align-items:center;justify-content:center;padding:24px;background:#111;text-align:center;}
#orientation-overlay section{max-width:360px;}
#landscape-button{padding:10px 14px;border:0;border-radius:6px;background:#4caf50;color:#fff;font-size:16px;}
#orientation-help{min-height:1.2em;color:#bbb;}
@media (orientation:portrait) and (max-width:900px){#orientation-overlay{display:flex;}}
</style>
</head>
<body>
<div id='orientation-overlay' role='dialog' aria-labelledby='orientation-title'>
<section>
<h2 id='orientation-title'>Use landscape mode</h2>
<p>Rotate your phone sideways for the best control experience.</p>
<button id='landscape-button' type='button'>Try landscape mode</button>
<p id='orientation-help' aria-live='polite'></p>
</section>
</div>
<div id='joystick-left' class='joystick'><div class='stick' id='stick-left'></div></div>
<div id='joystick-right' class='joystick'><div class='stick' id='stick-right'></div></div>
<details id='settings-menu'>
<summary>Settings</summary>
<nav><a href='/setup'>Network Setting</a></nav>
</details>
<button id='resync-btn' type='button'>Reset / Re-sync</button>
<button id='crawler-toggle' type='button' aria-pressed='false'>Crawler: OFF</button>
<div id='car-title'>{{CAR_NAME}}</div>
<div id='dbg'>Throttle: 0 | Steering: 0</div>
<div id='connection-status' aria-live='polite'>Connecting...</div>
<footer id='app-footer'>AI-SMART-RC v{{APP_VERSION}} &middot; By Idzwan Ibrahim</footer>
<script>
let leftVal=0,rightVal=0,crawlerMode=false;
const crawlerButton=document.getElementById('crawler-toggle');
const resyncButton=document.getElementById('resync-btn');
const connectionStatus=document.getElementById('connection-status');
const orientationHelp=document.getElementById('orientation-help');
let commandInFlight=false,commandQueued=false;
document.getElementById('landscape-button').addEventListener('click',async()=>{
    if(document.documentElement.requestFullscreen&&!document.fullscreenElement){
        try{await document.documentElement.requestFullscreen();}catch{}
    }
    if(screen.orientation&&screen.orientation.lock){
        try{await screen.orientation.lock('landscape');}
        catch{orientationHelp.textContent='Your browser cannot lock orientation. Rotate your phone manually.';}
    }else{
        orientationHelp.textContent='Your browser cannot lock orientation. Rotate your phone manually.';
    }
});
crawlerButton.addEventListener('click',()=>{
    crawlerMode=!crawlerMode;
    crawlerButton.textContent=`Crawler: ${crawlerMode?'ON':'OFF'}`;
    crawlerButton.classList.toggle('active',crawlerMode);
    crawlerButton.setAttribute('aria-pressed',String(crawlerMode));
});
function sendMove(){
    if(commandInFlight){commandQueued=true;return;}
    commandInFlight=true;
    const controller=new AbortController();
    const timeout=setTimeout(()=>controller.abort(),1200);
    fetch(`/move?throttle=${leftVal}&steering=${rightVal}&crawler=${crawlerMode?1:0}`,{
        cache:'no-store',
        signal:controller.signal
    }).then(response=>{
        if(!response.ok)throw new Error('Control request failed');
        connectionStatus.textContent='Connected';
    }).catch(()=>{
        connectionStatus.textContent='Connection lost or delayed';
    }).finally(()=>{
        clearTimeout(timeout);
        commandInFlight=false;
        if(commandQueued){commandQueued=false;sendMove();}
    });
}
function makeJoystick(joyId,stickId,useX,useY,onChange){
    const joy=document.getElementById(joyId);
    const stick=document.getElementById(stickId);
    let active=false,activePointer=null,rect=null,max=0;
    function start(e){active=true;activePointer=e.pointerId;joy.setPointerCapture(activePointer);rect=joy.getBoundingClientRect();max=rect.width/2-stick.offsetWidth/2;move(e);}
    function end(e){if(!active||e.pointerId!==activePointer)return;try{joy.releasePointerCapture(activePointer);}catch{}active=false;activePointer=null;stick.style.left='50%';stick.style.top='50%';onChange(0,0);}
    function move(e){if(!active||e.pointerId!==activePointer)return;rect=joy.getBoundingClientRect();max=rect.width/2-stick.offsetWidth/2;
        let x=e.clientX-rect.left-rect.width/2;let y=e.clientY-rect.top-rect.height/2;const dist=Math.sqrt(x*x+y*y);if(dist>max){x*=max/dist;y*=max/dist;}
        stick.style.left=(x+rect.width/2)+'px';stick.style.top=(y+rect.height/2)+'px';
        const vx=Math.round(x/max*50);const vy=Math.round(-(y/max)*50);
        onChange(useX?vx:0,useY?vy:0);}
    stick.addEventListener('pointerdown',start);
    document.addEventListener('pointerup',end);
    document.addEventListener('pointermove',move);
    stick.addEventListener('touchstart',e=>e.preventDefault(),{passive:false});
    return function(){
        if(active&&activePointer!==null){
            try{joy.releasePointerCapture(activePointer);}catch{}
        }
        active=false;activePointer=null;stick.style.left='50%';stick.style.top='50%';
    };
}
const resetLeftJoystick=makeJoystick('joystick-left','stick-left',false,true,(x,y)=>{leftVal=y;});
const resetRightJoystick=makeJoystick('joystick-right','stick-right',true,false,(x,y)=>{rightVal=x;});
resyncButton.addEventListener('click',()=>{
    resetLeftJoystick();
    resetRightJoystick();
    leftVal=0;rightVal=0; crawlerMode=false;
    crawlerButton.textContent='Crawler: OFF';
    crawlerButton.classList.remove('active');
    crawlerButton.setAttribute('aria-pressed','false');
    sendMove();
});
setInterval(()=>{document.getElementById('dbg').innerText=`Throttle: ${leftVal} | Steering: ${rightVal} | Crawler: ${crawlerMode?'ON':'OFF'}`;
sendMove();},50);
</script>
</body>
</html>
        )rawliteral";
        page.replace("{{CAR_NAME}}", escapeHtml(carName));
        page.replace("{{APP_VERSION}}", APP_VERSION);
        request->send(200, "text/html", page);
    });

    server.begin();
    Serial.println("Server started");
}

void loop() {
    static unsigned long lastLoop=0,lastDebug=0;
    unsigned long now=millis();

    if(now - lastLoop >= LOOP_MS){
        lastLoop = now;
        updateMotors(desiredThrottle,desiredSteering,crawlerMode);
    }

    if(now - lastDebug >= DEBUG_INTERVAL){
        lastDebug = now;
        Serial.printf("Desired: T=%d S=%d | Drive PWM=%d Steering PWM=%d\n",
                      desiredThrottle,desiredSteering,
                      currentDrivePWM,currentSteeringPWM);
    }

    if (provisionStartPending && millis() - provisionRequestedAt >= 500) {
        provisionStartPending = false;
        if (!startSetupAccessPoint(true)) {
            provisioningInProgress = false;
            provisioningFailed = true;
        } else {
            WiFi.disconnect(false, false);
            String hostname = carName;
            hostname.replace(" ", "-");
            WiFi.setHostname(hostname.c_str());
            WiFi.begin(savedSsid.c_str(), savedPassword.c_str());
            provisionStartedAt = millis();
        }
    }
    if (provisioningInProgress && !provisionStartPending) {
        if (WiFi.status() == WL_CONNECTED) {
            provisioningInProgress = false;
            provisioningFailed = false;
            setupMode = false;
            Serial.print("Connected. IP: ");
            Serial.println(WiFi.localIP());
        } else if (millis() - provisionStartedAt >= 20000) {
            WiFi.disconnect(false, false);
            provisioningInProgress = false;
            provisioningFailed = true;
            setupMode = true;
        }
    }
    if (!setupMode) {
        wifiSafety.handle();
    }
    delay(1);
}
