#include "combo_box_shadow.h"

#include <QApplication>
#include <QEvent>
#include <QGraphicsDropShadowEffect>
#include <QKeyEvent>
#include <QLayout>
#include <QPainterPath>
#include <QListView>
#include <QPainter>
#include <QPaintEvent>
#include <QScreen>
#include <QStyledItemDelegate>

namespace {

constexpr int kShadowMargin = 8;
constexpr qreal kBlurRadius = 10.0;
constexpr QPoint kShadowOffset(0, 4);
constexpr int kMaxVisibleRows = 12;

} // namespace

//--------------------------------------------------------------------------------------------------
class ComboBoxShadow::Popup final : public QFrame
{
public:
    explicit Popup(ComboBoxShadow* combo)
        : QFrame(nullptr, Qt::Popup | Qt::FramelessWindowHint),
          combo_(combo)
    {
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_OpaquePaintEvent, false);

        auto* effect = new QGraphicsDropShadowEffect(this);
        effect->setBlurRadius(kBlurRadius);
        effect->setOffset(kShadowOffset);
        effect->setColor(QColor(0, 0, 0, 120));
        setGraphicsEffect(effect);

        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(kShadowMargin, kShadowMargin, kShadowMargin, kShadowMargin);

        list_ = new QListView(this);
        list_->setModel(combo_->model());
        list_->setSelectionMode(QAbstractItemView::SingleSelection);
        list_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        list_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        list_->setFrameStyle(QFrame::NoFrame);
        list_->setItemDelegate(new QStyledItemDelegate(list_));
        list_->installEventFilter(this);
        layout->addWidget(list_);

        connect(list_, &QAbstractItemView::clicked, this, [this](const QModelIndex& index)
        {
            choose(index.row());
        });
    }

    void showPopup()
    {
        const int rows = qMin(combo_->count(), kMaxVisibleRows);
        const int row_height = rows ? list_->sizeHintForRow(0) : 0;
        int width = combo_->width();
        const QFontMetrics fm(list_->font());
        for (int i = 0; i < combo_->count(); ++i)
            width = qMax(width, fm.horizontalAdvance(combo_->itemText(i)) + 40);

        const QSize size(width, rows * row_height + 2 * kShadowMargin);
        QPoint top_left = combo_->mapToGlobal(QPoint(0, combo_->height()));
        QRect screen = combo_->screen() ? combo_->screen()->availableGeometry()
                                        : QGuiApplication::primaryScreen()->availableGeometry();
        if (top_left.x() + size.width() > screen.right())
            top_left.setX(screen.right() - size.width());
        if (top_left.y() + size.height() > screen.bottom() &&
            combo_->mapToGlobal(QPoint(0, 0)).y() - size.height() >= screen.top())
        {
            top_left.setY(combo_->mapToGlobal(QPoint(0, 0)).y() - size.height());
        }
        setGeometry(QRect(top_left, size));

        const int current = combo_->currentIndex();
        if (current >= 0 && current < combo_->count())
            list_->setCurrentIndex(combo_->model()->index(current, 0));

        show();
        raise();
        list_->setFocus();
    }

protected:
    bool eventFilter(QObject* object, QEvent* event) override
    {
        if (object == list_)
        {
            // The settings pages scroll the page under a combo; a wheel over the popup must not
            // change the current value.
            if (event->type() == QEvent::Wheel)
                return true;

            if (event->type() == QEvent::KeyPress)
            {
                auto* key = static_cast<QKeyEvent*>(event);
                const int row = list_->currentIndex().row();
                switch (key->key())
                {
                    case Qt::Key_Up:
                        list_->setCurrentIndex(combo_->model()->index(
                            row > 0 ? row - 1 : combo_->count() - 1, 0));
                        return true;
                    case Qt::Key_Down:
                        list_->setCurrentIndex(combo_->model()->index(
                            (row + 1) % combo_->count(), 0));
                        return true;
                    case Qt::Key_Enter:
                    case Qt::Key_Return:
                        choose(row);
                        return true;
                    case Qt::Key_Escape:
                        hide();
                        return true;
                    default:
                        break;
                }
            }
        }
        return QFrame::eventFilter(object, event);
    }

    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF area = QRectF(rect()).adjusted(kShadowMargin / 2.0, kShadowMargin / 2.0,
                                                   -kShadowMargin / 2.0, -kShadowMargin / 2.0);
        QPainterPath path;
        path.addRoundedRect(area, 6, 6);
        painter.fillPath(path, palette().color(QPalette::Window));
        painter.setPen(QPen(palette().color(QPalette::Mid), 1));
        painter.drawPath(path);
    }

    void hideEvent(QHideEvent* event) override
    {
        QFrame::hideEvent(event);
        combo_->setFocus();
    }

private:
    void choose(int row)
    {
        if (row < 0 || row >= combo_->count())
            return;

        combo_->setCurrentIndex(row);
        emit combo_->activated(row);
        hide();
    }

    ComboBoxShadow* combo_;
    QListView* list_ = nullptr;
};

//--------------------------------------------------------------------------------------------------
ComboBoxShadow::ComboBoxShadow(QWidget* parent)
    : QComboBox(parent)
{
    // Nothing
}

//--------------------------------------------------------------------------------------------------
ComboBoxShadow::~ComboBoxShadow()
{
    delete popup_;
}

//--------------------------------------------------------------------------------------------------
QWidget* ComboBoxShadow::popupWidget() const
{
    return popup_;
}

//--------------------------------------------------------------------------------------------------
void ComboBoxShadow::showPopup()
{
    if (count() == 0)
        return;

    if (!popup_)
        popup_ = new Popup(this);
    popup_->showPopup();
}

//--------------------------------------------------------------------------------------------------
void ComboBoxShadow::hidePopup()
{
    if (popup_)
        popup_->hide();
}
