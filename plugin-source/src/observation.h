#pragma once
namespace doctor {
enum class ObservationKind { Idle, Formal, Live };
// UI-thread only. Independent of Dock visibility. One acquisition slot for
// both modes, so switching always ends the existing observation first.
class ObservationState {
 ObservationKind kind_=ObservationKind::Idle;
public:
 ObservationKind kind() const noexcept {return kind_;}
 bool active() const noexcept {return kind_!=ObservationKind::Idle;}
 bool live() const noexcept {return kind_==ObservationKind::Live;}
 bool formal() const noexcept {return kind_==ObservationKind::Formal;}
 bool begin(ObservationKind next) noexcept {
  if(active()||next==ObservationKind::Idle)return false;
  kind_=next;return true;
 }
 bool end() noexcept {
  if(!active())return false;
  kind_=ObservationKind::Idle;return true;
 }
};
}
