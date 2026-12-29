#pragma once
#include <algorithm>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSaveFile>
#include <QtCore/QSignalBlocker>
#include <QtGui/QResizeEvent>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QStyleOptionButton>
#include <QtWidgets/QStyle>
#include <QtGui/QShowEvent>
#include <QtCore/QEvent>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

namespace hudintegration {
// Dock-only local preference. Never enters a preset, OBS profile or scene
// source. Missing/malformed old file defaults to the previous expanded UI.
inline bool loadControlsExpanded(const QString& path){
 if(path.isEmpty()||!QDir::isAbsolutePath(path))return true;
 QFile file(path);
 if(!file.open(QIODevice::ReadOnly)||file.size()<=0||file.size()>4096)return true;
 QJsonParseError error{};
 const auto doc=QJsonDocument::fromJson(file.readAll(),&error);
 if(error.error!=QJsonParseError::NoError||!doc.isObject())return true;
 const auto value=doc.object().value(QStringLiteral("expanded"));
 return value.isBool()?value.toBool():true;
}
inline bool saveControlsExpanded(const QString& path,bool expanded){
 if(path.isEmpty()||!QDir::isAbsolutePath(path))return false;
 if(!QDir().mkpath(QFileInfo(path).absolutePath()))return false;
 QSaveFile file(path);if(!file.open(QIODevice::WriteOnly))return false;
 const auto bytes=QJsonDocument(QJsonObject{{QStringLiteral("expanded"),expanded}}).toJson(QJsonDocument::Compact);
 return file.write(bytes)==bytes.size()&&file.commit();
}

// Use actual themed contents geometry, with a conservative extra safety
// allowance for OBS stylesheets. Prefer meaningful complete short captions.
class DockActionButton final:public QPushButton{
 QString caption_,shortCaption_;
 void fit(){
  const int room=usableCaptionWidth();
  const auto fm=fontMetrics();
  const QString base=fm.horizontalAdvance(caption_)<=room?caption_:shortCaption_;
  const QString display=fm.horizontalAdvance(base)<=room?base:fm.elidedText(base,Qt::ElideRight,room);
  if(text()!=display)setText(display);
 }
protected:
 void resizeEvent(QResizeEvent* e)override{QPushButton::resizeEvent(e);fit();}
 void showEvent(QShowEvent* e)override{QPushButton::showEvent(e);fit();}
 void changeEvent(QEvent* e)override{
  QPushButton::changeEvent(e);
  if(e->type()==QEvent::FontChange||e->type()==QEvent::StyleChange||e->type()==QEvent::ApplicationFontChange)fit();
 }
public:
 explicit DockActionButton(const QString& caption,const QString& shortCaption={},QWidget* parent=nullptr):QPushButton(caption,parent),caption_(caption),shortCaption_(shortCaption.isEmpty()?caption:shortCaption){
  setAccessibleName(caption_);setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);setMinimumWidth(0);
 }
 int usableCaptionWidth()const{
  QStyleOptionButton opt;initStyleOption(&opt);
  const int content=style()->subElementRect(QStyle::SE_PushButtonContents,&opt,this).width();
  return std::max(1,std::min(width()-32,content-10));
 }
};
class HudControlsSection final:public QWidget{
 QToolButton* toggle_=nullptr;
 QWidget* content_=nullptr;
 QVBoxLayout* controls_=nullptr;
 QString path_,expandTip_,collapseTip_;
 void showState(bool expanded){
  const QSignalBlocker guard(toggle_);
  toggle_->setChecked(expanded);
  toggle_->setArrowType(expanded?Qt::DownArrow:Qt::RightArrow);
  toggle_->setToolTip(expanded?collapseTip_:expandTip_);
  toggle_->setAccessibleDescription(toggle_->toolTip());
  content_->setVisible(expanded);
  updateGeometry();
 }
public:
 explicit HudControlsSection(const QString& title,const QString& path,
                             const QString& expandTip,const QString& collapseTip,
                             QWidget* parent=nullptr):
  QWidget(parent),path_(path),expandTip_(expandTip),collapseTip_(collapseTip){
  setObjectName("hudControlsSection");
  setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
  auto* layout=new QVBoxLayout(this);layout->setContentsMargins(0,0,0,0);layout->setSpacing(4);
  toggle_=new QToolButton(this);toggle_->setObjectName("hudControlsToggle");
  toggle_->setText(title);toggle_->setAccessibleName(title);
  toggle_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  toggle_->setAutoRaise(false);toggle_->setCheckable(true);
  toggle_->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
  toggle_->setMinimumWidth(0);toggle_->setMinimumHeight(24);
  toggle_->setFocusPolicy(Qt::StrongFocus);
  layout->addWidget(toggle_);
  content_=new QWidget(this);content_->setObjectName("hudControlsContent");
  content_->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
  controls_=new QVBoxLayout(content_);controls_->setContentsMargins(0,0,0,0);controls_->setSpacing(4);
  layout->addWidget(content_);
  showState(loadControlsExpanded(path_));
  connect(toggle_,&QToolButton::toggled,this,[this](bool expanded){
   showState(expanded);saveControlsExpanded(path_,expanded);
  });
 }
 void addButton(QPushButton* button){controls_->addWidget(button);}
 bool expanded()const{return toggle_->isChecked();}
};
}