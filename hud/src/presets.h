#pragma once
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QByteArray>
#include <QList>

namespace hudpresets {
constexpr qint64 maxBytes=1048576;
struct Factory {const char *id,*ru,*en,*json;};
// Immutable presets from the three original distribution files. No install-time
// copying or profile mutation; available even when the user directory is empty.
inline constexpr Factory factories[]={
 {"air","Эфир (автопоказ)","On air (auto)",R"json({"version":2,"layout":0,"theme":10,"stats":false,"auto":true,"window":30,"scale":100,"privacy":true})json"},
 {"monitor","Мониторинг","Monitoring",R"json({"version":2,"layout":2,"theme":13,"privacy":true,"window":300,"floor":3000,"jump":5,"load":90,"disk":10,"quality":2,"order":["state","time","alerts","rate","stats","fps","network","render","encoder","mic","game"]})json"},
 {"strip","Плашка (одна строка)","Single-row HUD",R"json({"version":2,"layout":5,"stats":false,"stripHeight":48,"valueSize":17,"labelSize":11,"radius":10,"theme":0})json"}
};
struct Item {QString key,label;bool factory;};
inline QString factoryKey(const char* id){return QStringLiteral("factory:")+QString::fromLatin1(id);}
inline QString userKey(const QString &name){return QStringLiteral("user:")+name;}
inline bool userFileName(const QString &name){
 if(name.isEmpty()||name=="."||name==".."||name.contains('/')||name.contains('\\')||name.contains(':')||name.contains(QChar(0)))return false;
 return QFileInfo(name).fileName()==name&&name.endsWith(".json",Qt::CaseInsensitive);
}
inline QString userName(const QString &key){
 if(!key.startsWith("user:"))return {};
 auto name=key.mid(5);return userFileName(name)?name:QString{};
}
inline QString filePath(const QString &root,const QString &key){
 if(root.isEmpty()||!QDir::isAbsolutePath(root))return {};
 const auto name=userName(key);if(name.isEmpty())return {};
 const auto path=QDir(root).filePath(name);
 QFileInfo info(path);
 if(!info.isFile()||info.isSymLink())return {};
 return path;
}
inline QList<Item> items(const QString &root,bool russian){
 QList<Item> out;
 for(const auto &f:factories)
  out.append({factoryKey(f.id),(russian?QString::fromUtf8("Заводской · "):QStringLiteral("Factory · "))+QString::fromUtf8(russian?f.ru:f.en),true});
 if(root.isEmpty()||!QDir::isAbsolutePath(root))return out;
 QDir dir(root);
 for(const auto &info:dir.entryInfoList({"*.json"},QDir::Files|QDir::NoSymLinks,QDir::Name|QDir::IgnoreCase)){
  const auto name=info.fileName();if(!userFileName(name)||info.isSymLink())continue;
  out.append({userKey(name),(russian?QString::fromUtf8("Мой · "):QStringLiteral("My · "))+name,false});
 }
 return out;
}
inline bool parse(const QByteArray &bytes,QJsonObject &result,QString &error){
 if(bytes.isEmpty()||bytes.size()>maxBytes){error=QStringLiteral("Empty or too large JSON");return false;}
 QJsonParseError e;
 const auto doc=QJsonDocument::fromJson(bytes,&e);
 if(e.error!=QJsonParseError::NoError){error=e.errorString();return false;}
 if(!doc.isObject()||doc.object().isEmpty()){error=QStringLiteral("JSON object is empty or invalid");return false;}
 auto obj=doc.object();
 if(obj.contains("version")&&(!obj["version"].isDouble()||obj["version"].toDouble()!=obj["version"].toInt()||obj["version"].toInt()<1||obj["version"].toInt()>2)){error=QStringLiteral("Unsupported preset version");return false;}
 if(obj.contains("skin"))obj["theme"]=obj.take("skin");
 result=obj;error.clear();return true;
}
inline bool builtin(const QString &key,QJsonObject &result,QString &error){
 for(const auto &f:factories)if(key==factoryKey(f.id))return parse(QByteArray(f.json),result,error);
 error=QStringLiteral("Unknown factory preset");return false;
}
inline bool read(const QString &path,QJsonObject &result,QString &error){
 QFile file(path);
 if(path.isEmpty()||!file.open(QIODevice::ReadOnly)){error=file.errorString();return false;}
 if(file.size()<=0||file.size()>maxBytes){error=QStringLiteral("Empty or too large JSON");return false;}
 const auto bytes=file.read(maxBytes+1);
 if(file.error()!=QFile::NoError){error=file.errorString();return false;}
 return parse(bytes,result,error);
}
// Export a portable copy, never silently write back to the chosen preset.
// A font family selection survives; the local absolute TTF path is omitted.
inline QJsonObject exportCopy(QJsonObject obj){obj["version"]=2;obj.remove("ttf");return obj;}
inline QString safeNewName(QString input){
 input=input.trimmed();
 if(input.endsWith(".json",Qt::CaseInsensitive))input.chop(5);
 if(input.isEmpty()||input=="."||input==".."||input.endsWith('.')||input.endsWith(' ')||input.size()>180)return {};
 for(const auto ch:input)if(ch.unicode()<32||QStringLiteral("<>:\"/\\|?*").contains(ch))return {};
 const auto upper=input.section('.',0,0).toUpper();
 if(upper=="CON"||upper=="PRN"||upper=="AUX"||upper=="NUL"||
   (upper.size()==4&&(upper.startsWith("COM")||upper.startsWith("LPT"))&&upper.at(3)>='1'&&upper.at(3)<='9'))return {};
 return input+".json";
}
}
