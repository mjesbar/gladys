// Onboarding Bridge - Shows the first-use mic tip until it has been dismissed TIP_LIMIT times.

#include "onboarding.hpp"

#include <QMetaObject>

#include "../data/data.hpp"

namespace {

constexpr int TIP_LIMIT = 3;

}  // namespace

OnboardingBridge::OnboardingBridge(Data* data, QObject* parent) : QObject(parent), m_data(data) {}

bool OnboardingBridge::tip_pending() const {
  int shown = -1;
  QMetaObject::invokeMethod(
    m_data, "read_tip_shown_count", Qt::BlockingQueuedConnection, Q_RETURN_ARG(int, shown));
  return shown >= 0 && shown < TIP_LIMIT;  // a failed read (-1) hides the tip
}

void OnboardingBridge::mark_tip_shown() {
  QMetaObject::invokeMethod(m_data, "increment_tip_shown_count", Qt::BlockingQueuedConnection);
}
