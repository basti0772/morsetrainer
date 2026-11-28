#include "EventMode.h"
#include "ChallengePages.h"
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <esp_partition.h>
#include <esp_random.h>

namespace {
WebServer server(80);
struct EventInfo { char title[81], date[11], club[65], call[17]; };
struct Participant {
  uint32_t version;
  EventInfo event;
  char name[65];
  uint8_t wpm, repeats;
  uint16_t correct;
  uint32_t errors;
};
EventInfo info{"Namens-Challenge", "", "", ""};
Participant current{};
char currentId[9]{};
bool storage = false;
uint32_t listVersion;
constexpr char tempPath[] = "/challenge.tmp";
constexpr char directory[] = "/passed";

String json(const char* s) {
  String out = "\"";
  while (*s) { if (*s == '"' || *s == '\\') out += '\\'; out += *s++; }
  return out + '"';
}
String metadata(const EventInfo& e) {
  return String("{\"event\":") + json(e.title) + ",\"date\":" + json(e.date) +
      ",\"club\":" + json(e.club) + ",\"call\":" + json(e.call) + "}";
}
void reply(int code, const String& body) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json; charset=utf-8", body);
}
void fail(int code, const char* msg) { reply(code, String("{\"error\":")+json(msg)+"}"); }
bool writableRequest() {
  if (server.header("X-Challenge") == "1") return true;
  fail(403, "Bitte die lokale Bedienseite verwenden.");
  return false;
}
bool validId(const String& id) {
  if (id.length() != 8) return false;
  for (char c : id) if (!isxdigit((unsigned char)c)) return false;
  return true;
}
String pathFor(const String& id) { return String(directory)+"/"+id; }
bool mountRecords() {
  if (!LittleFS.begin(false)) {
    // Only initialise an unused partition. A mount error must never erase records.
    auto part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "spiffs");
    if (!part) return false;
    uint8_t buf[512];
    for (size_t pos = 0; pos < part->size; pos += sizeof(buf)) {
      size_t n = std::min(sizeof(buf), size_t(part->size-pos));
      if (esp_partition_read(part, pos, buf, n) != ESP_OK) return false;
      for (size_t i=0; i<n; ++i) if (buf[i] != 0xff) return false;
    }
    if (!LittleFS.begin(true)) return false;
  }
  return LittleFS.exists(directory) || LittleFS.mkdir(directory);
}
bool readRecord(const String& path, Participant& p) {
  File f = LittleFS.open(path);
  return f && f.size()==sizeof(p) && f.read((uint8_t*)&p,sizeof(p))==sizeof(p) &&
      p.version==1 && !p.name[64] && !p.event.title[80] && !p.event.date[10] &&
      !p.event.club[64] && !p.event.call[16];
}
bool save(const NameGame& g) {
  if (!storage || !currentId[0]) return false;
  String path = pathFor(currentId);
  current.correct = g.correct; current.errors = g.errors;
  Participant check{};
  if (LittleFS.exists(path)) return readRecord(path, check) && !memcmp(&current,&check,sizeof(check));
  File f = LittleFS.open(tempPath, FILE_WRITE);
  if (!f) return false;
  bool ok = f.write((const uint8_t*)&current,sizeof(current))==sizeof(current);
  f.close();
  return ok && readRecord(tempPath,check) && !memcmp(&current,&check,sizeof(check)) &&
      LittleFS.rename(tempPath,path);
}
bool number(const String& s, int lo, int hi, int& value) {
  if (!s.length() || s.length()>3) return false;
  for (char c : s) if (c<'0'||c>'9') return false;
  value=s.toInt(); return value>=lo && value<=hi;
}
template<size_t N> bool field(const char* key, char (&out)[N]) {
  if (!server.hasArg(key)) return false;
  String v=server.arg(key); v.trim();
  if (v.length()>=N) return false;
  for (char c : v) if ((uint8_t)c < 32 || c==127) return false;
  v.toCharArray(out,N); return true;
}
bool dateValid(const char* date) {
  if (!*date) return true;
  if (strlen(date)!=10 || date[4]!='-' || date[7]!='-') return false;
  for (int i=0;i<10;++i) if (i!=4 && i!=7 && !isdigit((unsigned char)date[i])) return false;
  int year=atoi(date), month=atoi(date+5), day=atoi(date+8);
  const int days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
  return year>0 && month>=1 && month<=12 && day>=1 &&
      day<=days[month-1]+(month==2 && year%4==0 && (year%100!=0 || year%400==0));
}
void changeEvent() {
  if (!writableRequest()) return;
  EventInfo e{};
  if (!field("event",e.title) || !*e.title || !field("date",e.date) || !dateValid(e.date) ||
      !field("club",e.club) || !field("call",e.call)) return fail(400,"Veranstaltungsdaten prüfen.");
  Preferences p;
  if (!p.begin("name-event") || p.putBytes("info1",&e,sizeof(e))!=sizeof(e)) return fail(507,"Speichern fehlgeschlagen.");
  info=e; reply(200,metadata(info));
}
void start() {
  if (!writableRequest()) return;
  if (!storage) return fail(503,"LittleFS ist nicht verfügbar.");
  String name=server.arg("name"); name.trim();
  char letters[25]; int speed, repeats;
  if (strlen(name.c_str())!=name.length() || !normalizeName(name.c_str(),letters) ||
      !number(server.arg("wpm"),5,40,speed) || !number(server.arg("repeats"),1,10,repeats))
    return fail(400,"Name (1–24 Morsebuchstaben), WPM (5–40) und Wiederholungen (1–10) prüfen.");
  char id[9];
  do { snprintf(id,sizeof(id),"%08lx",(unsigned long)esp_random()); } while (LittleFS.exists(pathFor(id)));
  if (!eventCommand(EventCommand::Start,name.c_str(),speed,repeats)) return fail(409,"Es läuft bereits ein Training.");
  current={}; current.version=1; current.event=info; current.wpm=speed; current.repeats=repeats;
  name.toCharArray(current.name,sizeof(current.name)); strcpy(currentId,id);
  reply(201,"{}");
}
void status() {
  NameGame g=eventSnapshot();
  String body; body.reserve(410);
  body = String("{\"phase\":")+int(g.stage)+",\"status\":"+json(stageLabel(g.stage))+",\"name\":"+json(g.name)
       +",\"correct\":"+g.correct+",\"total\":"+g.total()+",\"errors\":"+g.errors+
       ",\"feedback\":"+json(g.feedback)+",\"version\":"+listVersion+",\"storage\":"+(storage?"true":"false")+"}";
  reply(200,body);
}
String csvField(const char* s) {
  String out="\"";
  if (*s && strchr("=+-@",*s)) out += '\'';
  for (;*s;++s) { if (*s=='"') out+='"'; out+=*s; }
  return out+'"';
}
String nameCode(const char* name) {
  String result;
  char part[65]{}, normalized[25]; size_t len=0;
  for (const char* p=name;;++p) {
    if (!*p || *p==' ' || *p=='-' || *p=='\'') {
      if (len) {
        part[len]=0;
        if (!normalizeName(part,normalized)) return "";
        if (result.length()) result+=" / ";
        for (const char* c=normalized;*c;++c) { if (c!=normalized) result+=' '; result+=morseFor(*c); }
        len=0;
      }
      if (!*p) break;
    } else part[len++]=*p;
  }
  return result;
}
void list(bool csv) {
  if (!storage) return fail(503,"Teilnehmerspeicher nicht verfügbar.");
  File root=LittleFS.open(directory);
  if (!root || !root.isDirectory()) return fail(500,"Teilnehmerliste nicht lesbar.");
  if (csv) server.sendHeader("Content-Disposition","attachment; filename=namens-challenge.csv");
  server.sendHeader("Cache-Control","no-store");
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200,csv?"text/csv; charset=utf-8":"application/json; charset=utf-8","");
  server.sendContent(csv?"\xef\xbb\xbfName;Veranstaltung;Datum;Ortsverband;Rufzeichen;WPM;Wiederholungen;Richtig;Fehlversuche\r\n":"[");
  bool first=true;
  for (File f=root.openNextFile(); f; f=root.openNextFile()) {
    String id=f.name(); f.close();
    Participant p{};
    if (!validId(id) || !readRecord(pathFor(id),p)) continue;
    if (csv) server.sendContent(csvField(p.name)+";"+csvField(p.event.title)+";"+csvField(p.event.date)+";"+
        csvField(p.event.club)+";"+csvField(p.event.call)+";"+p.wpm+";"+p.repeats+";"+p.correct+";"+p.errors+"\r\n");
    else server.sendContent(String(first?"":",")+"{\"id\":"+json(id.c_str())+",\"name\":"+json(p.name)+"}");
    first=false;
  }
  if (!csv) server.sendContent("]");
  server.sendContent("");
}
void participant() {
  String uri=server.uri();
  const String prefix="/api/participants/";
  if (!uri.startsWith(prefix)) return fail(404,"Nicht gefunden.");
  String id=uri.substring(prefix.length());
  if (!validId(id)) return fail(404,"Unbekannte Urkunde.");
  if (!storage) return fail(503,"Teilnehmerspeicher nicht verfügbar.");
  String path=pathFor(id);
  if (!LittleFS.exists(path)) return fail(404,"Teilnehmer nicht gefunden.");
  if (server.method()==HTTP_DELETE) {
    if (!writableRequest()) return;
    if (!LittleFS.remove(path)) return fail(500,"Löschen fehlgeschlagen.");
    ++listVersion; reply(200,"{}"); return;
  }
  if (server.method()!=HTTP_GET) return fail(405,"Methode nicht unterstützt.");
  Participant p{};
  if (!readRecord(path,p)) return fail(500,"Datensatz nicht lesbar.");
  reply(200,String("{\"name\":")+json(p.name)+",\"morse\":"+json(nameCode(p.name).c_str())+
      ",\"eventInfo\":"+metadata(p.event)+"}");
}
void routes() {
  const char* headers[]={"X-Challenge"}; server.collectHeaders(headers,1);
  server.on("/",HTTP_GET,[]{server.send_P(200,"text/html; charset=utf-8",dashboard);});
  server.on("/urkunde",HTTP_GET,[]{server.send_P(200,"text/html; charset=utf-8",certificate);});
  server.on("/api/status",HTTP_GET,status);
  server.on("/api/event",HTTP_GET,[]{reply(200,metadata(info));});
  server.on("/api/event",HTTP_POST,changeEvent);
  server.on("/api/training",HTTP_POST,start);
  server.on("/api/training",HTTP_DELETE,[]{
    if (!writableRequest()) return;
    if (!eventCommand(EventCommand::Abort)) return fail(409,"Speichervorgang läuft.");
    reply(200,"{}");
  });
  server.on("/api/retry",HTTP_POST,[]{
    if (!writableRequest()) return;
    if (!eventCommand(EventCommand::Retry)) return fail(409,"Keine ausstehende Speicherung.");
    reply(200,"{}");
  });
  server.on("/api/participants",HTTP_GET,[]{list(false);});
  server.on("/api/participants.csv",HTTP_GET,[]{list(true);});
  server.onNotFound(participant);
}
}
void eventWebTask(void*) {
  Preferences p;
  if (p.begin("name-event",true)) {
    if (p.getBytesLength("info1")==sizeof(info)) p.getBytes("info1",&info,sizeof(info));
    p.end();
  }
  storage=mountRecords();
  routes();
  bool running=false;
  for (;;) {
    if (eventEnabled()) {
      if (!running) {
        if (!WiFi.softAP(eventSsid,eventPassword)) {
          setEventNetwork(NetworkState::Failed); vTaskDelay(pdMS_TO_TICKS(600)); continue;
        }
        server.begin(); running=true;
      }
      setEventNetwork(NetworkState::Online);
      if (eventSnapshot().stage==Stage::Saving) {
        bool ok=save(eventSnapshot());
        if (ok) ++listVersion;
        eventCommand(ok?EventCommand::Saved:EventCommand::SaveFailed);
      }
      server.handleClient();
    } else if (running) {
      server.stop(); WiFi.softAPdisconnect(true); running=false;
    }
    vTaskDelay(pdMS_TO_TICKS(running?2:50));
  }
}
