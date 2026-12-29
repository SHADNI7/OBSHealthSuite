QStringList journal;
QSet<QString> active;
void alert(QString name,bool on){
 if(!on){active.remove(name);return;}
 if(active.contains(name))return;
 active.insert(name);
 journal.prepend(QTime::currentTime().toString("HH:mm:ss  ")+name);
 if(journal.size()>40)journal.removeLast();
}
