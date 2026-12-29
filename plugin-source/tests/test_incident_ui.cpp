#include "incident_ui.h"
#include <QtWidgets/QApplication>
#include <QtCore/QPointer>
#include <cstdlib>
#include <iostream>
#define CHECK(x) do { if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;} } while(0)
int main(int argc,char **argv){
 QApplication app(argc,argv);doctor::IncidentSnapshot s=doctor::describeIncident(doctor::IncidentDisconnected,false);s.elapsedMs=300000;s.utc=QDateTime::currentDateTimeUtc();
 for(int n=0;n<40;++n){doctor::Sample v;v.elapsedMs=n*7000;v.values["fps"]=n%5==0?QJsonValue(QJsonValue::Null):QJsonValue(55.+n/10.);s.samples.append(v);}
 QPointer<QDialog> d=doctor::showIncidentDialog(nullptr,s);app.processEvents();CHECK(d&&d->isVisible()&&!d->isModal());auto *combo=d->findChild<QComboBox*>("incidentMetric");auto *summary=d->findChild<QLabel*>("incidentSummary");CHECK(combo&&summary&&combo->count()==int(doctor::incidentMetrics.size()));CHECK(summary->text().contains(QString::fromUtf8("Последнее измерение")));
 combo->setCurrentIndex(2);app.processEvents();CHECK(summary->text().contains(QString::fromUtf8("Нет измерений")));CHECK(!d->grab().isNull());d->close();app.sendPostedEvents(nullptr,QEvent::DeferredDelete);CHECK(!d);std::cout<<"Incident dialog: frozen graph, actual missing data, metric switch, nonmodal closure PASS\n";
}
