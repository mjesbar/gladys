// Onboarding Bridge - Shows the first-use mic tip until it has been dismissed TIP_LIMIT times.

#ifndef UI_ONBOARDING_BRIDGE_HPP
#define UI_ONBOARDING_BRIDGE_HPP

#include <QObject>

class Data;

class OnboardingBridge : public QObject {
  Q_OBJECT

 public:
  explicit OnboardingBridge(Data* data, QObject* parent = nullptr);

  Q_INVOKABLE bool tip_pending() const;  // true while fewer than TIP_LIMIT dismissals are stored
  Q_INVOKABLE void mark_tip_shown();     // counts one "Got it" dismissal

 private:
  Data* m_data;
};

#endif  // UI_ONBOARDING_BRIDGE_HPP
