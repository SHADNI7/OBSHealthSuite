#include "favorites_ui.h"
#include <QApplication>
#include <QKeyEvent>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static void settle(){for(int n=0;n<6;++n)QApplication::processEvents();}
int main(int argc,char **argv){
 QApplication a(argc,argv);OrderPicker picker;picker.resize(300,480);picker.show();
 quint64 mask=favoriteBit(0)|favoriteBit(1);int calls=0;QVector<int> order;picker.onChanged=[&](quint64 m,const QVector<int>&o){mask=m;order=o;++calls;};
 picker.setSelection(mask,{0,1,2});settle();CHECK(calls==0);
 auto *list=picker.findChild<QListWidget*>("metricOrderList");auto *up=picker.findChild<QPushButton*>("metricOrderUp"),*down=picker.findChild<QPushButton*>("metricOrderDown");CHECK(list&&up&&down&&list->dragDropMode()==QAbstractItemView::InternalMove);
 list->setCurrentRow(1);up->click();CHECK(calls==1&&order[0]==1&&order[1]==0&&mask==(favoriteBit(0)|favoriteBit(1)));
 QKeyEvent key(QEvent::KeyPress,Qt::Key_Down,Qt::AltModifier);QApplication::sendEvent(list,&key);CHECK(calls==2&&order[0]==0&&order[1]==1);
 CHECK(list->model()->moveRows({},1,1,{},0));settle();CHECK(calls==3&&order[0]==1&&order[1]==0);
 list->item(0)->setCheckState(Qt::Unchecked);CHECK(calls==4&&!(mask&favoriteBit(1))&&order[0]==1);
 list->item(0)->setCheckState(Qt::Checked);CHECK(calls==5&&(mask&favoriteBit(1))&&order[0]==1);
 FavoritesDock favorites;Settings s;s.favoriteMetrics=mask;s.favoriteOrder=order;favorites.setSettings(s);favorites.resize(260,240);favorites.show();settle();
 auto *rows=favorites.findChild<QWidget*>("favoritesRows");CHECK(rows&&rows->layout()->count()==2);
 CHECK(rows->layout()->itemAt(0)->widget()->property("metricKey").toString()==QString::fromLatin1(favoriteSpecs[1].key));
 CHECK(rows->layout()->itemAt(1)->widget()->property("metricKey").toString()==QString::fromLatin1(favoriteSpecs[0].key));
 s.favoriteMetrics=favoriteBit(0);favorites.setSettings(s);settle();CHECK(rows->layout()->count()==1);
 s.favoriteMetrics=mask;favorites.setSettings(s);settle();CHECK(rows->layout()->itemAt(0)->widget()->property("metricKey").toString()==QString::fromLatin1(favoriteSpecs[1].key));
 std::cout<<"PASS order picker Qt model row move, up/down, Alt keyboard, checkbox preserve and favorites readd original position\n";
}
