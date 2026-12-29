#pragma once
#include "model.h"
#include <QtWidgets/QApplication>
#include <QtGui/QFontDatabase>
#include <QtGui/QFontInfo>
namespace doctor::ui_detail {
inline Settings resolveAppearanceSettings(Settings s){
 s=normalize(s);s.fontFamily=resolveFontFamilyPreference(s.fontFamily,QFontDatabase::families());return s;
}
inline QFont resolvedDoctorFont(const QString &requested,int pointSize){
 const auto family=resolveFontFamilyPreference(requested,QFontDatabase::families());
 QFont f=QApplication::font();if(!family.isEmpty())f.setFamily(family);
 f.setPointSize(pointSize);f.setHintingPreference(QFont::PreferFullHinting);
 const QString effective=QFontInfo(f).family();if(!effective.isEmpty())f.setFamily(effective);
 return f;
}
inline QString doctorFontFamilyCss(const QFont&font){
 QString family=QFontInfo(font).family();if(family.isEmpty())family=font.family();
 family.replace(QChar(92),QString(2,QChar(92)));
 family.replace(QChar(34),QString(QChar(92))+QChar(34));
 return QStringLiteral("font-family:")+QChar(34)+family+QChar(34)+QStringLiteral(";");
}
inline QString doctorFontCss(const QFont&font){
 return doctorFontFamilyCss(font)+QStringLiteral("font-size:")+QString::number(font.pointSizeF())+QStringLiteral("pt;");
}
} // namespace doctor::ui_detail
