#ifndef COMMON_DESKTOP_COMBO_BOX_SHADOW_H
#define COMMON_DESKTOP_COMBO_BOX_SHADOW_H

#include <QComboBox>
#include <QPointer>

// A combo box whose drop-down is our own popup with an explicit soft drop shadow.
class ComboBoxShadow final : public QComboBox
{
    Q_OBJECT

public:
    explicit ComboBoxShadow(QWidget* parent = nullptr);
    ~ComboBoxShadow() final;

    QWidget* popupWidget() const;

    void showPopup() override;
    void hidePopup() override;

private:
    class Popup;
    QPointer<Popup> popup_;
};

#endif // COMMON_DESKTOP_COMBO_BOX_SHADOW_H
