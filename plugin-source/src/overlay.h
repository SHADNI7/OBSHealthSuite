#pragma once
#include "model.h"
#include <obs-module.h>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtGui/QFontMetrics>
#include <atomic>
namespace doctor::overlay {
// All texture mutation is under the OBS graphics context. video_render is
// already in that context, so it only reads a texture and draws a sprite.
// No render-thread allocation, QPainter, mutex, telemetry poll or logging.
inline gs_texture_t *texture=nullptr;
inline QString lastSignature;
inline std::atomic<int> visibleInstances{0};
struct Instance {std::atomic<bool> showing{false};};
inline void onShow(void *opaque){
 auto *instance=static_cast<Instance*>(opaque);
 if(instance&&!instance->showing.exchange(true,std::memory_order_relaxed))visibleInstances.fetch_add(1,std::memory_order_relaxed);
}
inline void onHide(void *opaque){
 auto *instance=static_cast<Instance*>(opaque);
 if(instance&&instance->showing.exchange(false,std::memory_order_relaxed))visibleInstances.fetch_sub(1,std::memory_order_relaxed);
}
inline constexpr uint32_t width=460,height=82;
inline void clear(){
 if(!texture){lastSignature.clear();return;}
 obs_enter_graphics();gs_texture_destroy(texture);texture=nullptr;obs_leave_graphics();
 lastSignature.clear();
}
inline void update(const QVector<Finding> &active){
 if(visibleInstances.load(std::memory_order_relaxed)<=0){clear();return;}
 const Finding *top=nullptr;
 for(const auto &f:active)if(f.severity!=Severity::Info&&(!top||f.severity>top->severity))top=&f;
 if(!top){clear();return;}
 const QString signature=top->id+":"+severityName(top->severity);
 if(texture&&signature==lastSignature)return; // only actual warning changes redraw texture
 // Never put scene names, paths, output URLs, audio device names or detailed
 // private diagnostic strings into the overlay.
 QImage img(int(width),int(height),QImage::Format_RGBA8888_Premultiplied);
 if(img.isNull())return;
 img.fill(Qt::transparent);QPainter p(&img);
 p.setRenderHint(QPainter::Antialiasing,true);
 QColor accent=top->severity==Severity::Critical?QColor("#ff626d"):QColor("#ffd166");
 p.setPen(QPen(accent,2));p.setBrush(QColor(13,25,34,230));p.drawRoundedRect(QRectF(1,1,width-2,height-2),12,12);
 p.setPen(Qt::NoPen);p.setBrush(accent);p.drawEllipse(QPointF(26,41),7,7);
 QFont h("Segoe UI");h.setPixelSize(13);h.setBold(true);p.setFont(h);p.setPen(accent);
 p.drawText(QRect(44,8,width-56,22),Qt::AlignVCenter|Qt::AlignLeft,QStringLiteral("OBS STABILITY DOCTOR  /  ")+severityName(top->severity));
 QFont body("Segoe UI");body.setPixelSize(18);body.setBold(true);p.setFont(body);p.setPen(QColor("#f0f7fa"));
 const QString text=QString::fromUtf8("Проверьте: ")+top->category;
 p.drawText(QRect(44,33,width-56,40),Qt::AlignVCenter|Qt::AlignLeft,QFontMetrics(body).elidedText(text,Qt::ElideRight,width-56));
 p.end();
 obs_enter_graphics();
 if(!texture)texture=gs_texture_create(width,height,GS_RGBA,1,nullptr,GS_DYNAMIC);
 if(texture){gs_texture_set_image(texture,img.constBits(),img.bytesPerLine(),false);lastSignature=signature;}
 obs_leave_graphics();
}
inline void render(void*,gs_effect_t *effect){
 if(!effect||!texture)return;
 auto param=gs_effect_get_param_by_name(effect,"image");if(!param)return;
 gs_effect_set_texture(param,texture);gs_blend_state_push();gs_blend_function(GS_BLEND_ONE,GS_BLEND_INVSRCALPHA);
 gs_draw_sprite(texture,0,0,0);gs_blend_state_pop();
}
inline void registerSource(){
 obs_source_info info{};
 info.id="obs_stability_doctor_warning";info.type=OBS_SOURCE_TYPE_INPUT;info.output_flags=OBS_SOURCE_VIDEO;
 info.get_name=[](void*){return "OBS Stability Doctor — предупреждение";};
 info.create=[](obs_data_t*,obs_source_t*)->void*{return new Instance;};
 info.destroy=[](void*ptr){onHide(ptr);delete static_cast<Instance*>(ptr);};
 info.show=onShow;info.hide=onHide;
 info.get_width=[](void*)->uint32_t{return width;};
 info.get_height=[](void*)->uint32_t{return height;};
 info.video_render=render;
 info.get_properties=[](void*)->obs_properties_t*{
  auto p=obs_properties_create();
  auto text=obs_properties_add_text(p,"doctor_info","OBS Stability Doctor",OBS_TEXT_INFO);
  obs_property_set_long_description(text,"Показывает только категорию предупреждения активного теста. Если предупреждений нет, источник прозрачен. Плагин не добавляет источники автоматически.");
  return p;
 };
 obs_register_source(&info);
}
}
