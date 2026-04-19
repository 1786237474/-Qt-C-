#include "selectable_bubble_label.h"

#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QShortcut>
#include <QtMath>
#include <QTextDocument>

QPointer<SelectableBubbleLabel> SelectableBubbleLabel::activeBubble_ = nullptr;

namespace {

QPointer<QShortcut> gBubbleCopyShortcut = nullptr;
static constexpr int kBubbleFontPx = 13;
static constexpr int kMinAsciiRunChars = 12;

QString normalizeLineBreaks(const QString &text)
{
    QString out = text;
    out.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    out.replace(QChar('\r'), QChar('\n'));
    return out;
}

QString injectAsciiSoftBreaks(const QString &text, const QFontMetricsF &fm, int maxTextWidth)
{
    static const QChar kSoftBreak(0x200B);
    const qreal wrapLimit = qMax(1, maxTextWidth);

    QString out;
    out.reserve(text.size() + text.size() / 12 + 4);

    qreal runWidth = 0.0;
    int runChars = 0;
    for (const QChar ch : text) {
        if (ch == QChar('\n') || ch == QChar('\r')) {
            runWidth = 0.0;
            runChars = 0;
            out.append(ch);
            continue;
        }

        // Keep CJK native wrapping; only add break opportunities for long ASCII runs.
        const bool isAsciiRunChar = (ch.unicode() <= 0x7F) && !ch.isSpace();
        if (isAsciiRunChar) {
            const qreal w = qMax(1.0, fm.horizontalAdvance(ch));
            ++runChars;
            if (runWidth > 0.0 && (runWidth + w) > wrapLimit) {
                if (runChars >= kMinAsciiRunChars) {
                    out.append(kSoftBreak);
                }
                runWidth = 0.0;
                runChars = 1;
            }
            out.append(ch);
            runWidth += w;
            continue;
        }

        out.append(ch);
        runWidth = 0.0;
        runChars = 0;
    }

    return out;
}

QString buildBubbleHtml(const QString &displayText)
{
    QString escaped = displayText.toHtmlEscaped();
    escaped.replace(QChar(0x200B), QStringLiteral("&#8203;"));
    escaped.replace(QChar('\n'), QStringLiteral("<br/>"));

    return QStringLiteral(
               "<div style=\"font-size:13px; white-space:pre-wrap; word-wrap:break-word; overflow-wrap:anywhere; max-width:100%;\">%1</div>")
        .arg(escaped);
}

QString stripSoftBreakPoints(const QString &text)
{
    QString out = text;
    out.remove(QChar(0x200B));
    out.replace(QChar(0x2029), QChar('\n'));
    return out;
}

} // namespace

SelectableBubbleLabel::SelectableBubbleLabel(QWidget *parent)
    : QLabel(parent)
{
    QFont bubbleFont = font();
    bubbleFont.setPixelSize(kBubbleFontPx);
    setFont(bubbleFont);

    setWordWrap(true);
    setTextFormat(Qt::RichText);
    setFocusPolicy(Qt::StrongFocus);
    setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    setContextMenuPolicy(Qt::DefaultContextMenu);
    setAlignment(Qt::AlignLeft | Qt::AlignTop);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    setContentsMargins(0, 0, 0, 0);
    applyBubbleStyle();

    if (gBubbleCopyShortcut == nullptr) {
        QWidget *host = window();
        if (host == nullptr) {
            host = this;
        }
        gBubbleCopyShortcut = new QShortcut(QKeySequence::Copy, host);
        gBubbleCopyShortcut->setContext(Qt::ApplicationShortcut);
        auto triggerCopy = []() {
            SelectableBubbleLabel *bubble = SelectableBubbleLabel::activeBubble_;
            if (bubble == nullptr) {
                bubble = qobject_cast<SelectableBubbleLabel *>(QApplication::focusWidget());
            }
            if (bubble != nullptr) {
                bubble->copySelectedOrAll();
            }
        };
        QObject::connect(gBubbleCopyShortcut, &QShortcut::activated, host, triggerCopy);
        QObject::connect(gBubbleCopyShortcut, &QShortcut::activatedAmbiguously, host, triggerCopy);
    }
}

void SelectableBubbleLabel::setBubbleText(const QString &text)
{
    bubbleText_ = text;
    refreshDisplayText();
    updateGeometry();
    update();
}

QString SelectableBubbleLabel::bubbleText() const
{
    return bubbleText_;
}

void SelectableBubbleLabel::setOutgoing(bool outgoing)
{
    outgoing_ = outgoing;
    applyBubbleStyle();
    refreshDisplayText();
    updateGeometry();
    update();
}

void SelectableBubbleLabel::setBubbleMaxTextWidth(int width)
{
    const int normalized = qMax(1, width);
    if (bubbleMaxTextWidth_ == normalized) {
        return;
    }
    bubbleMaxTextWidth_ = normalized;
    setMaximumWidth(normalized);
    setMinimumWidth(0);
    refreshDisplayText();
    updateGeometry();
    update();
}

void SelectableBubbleLabel::refreshDisplayText()
{
    const QFontMetricsF fm(fontMetrics());
    const int borderAndPadX = (outgoing_ ? 0 : (kBorderPx * 2)) + (kPadX * 2);
    const int maxOuterWidth = qMax(1, bubbleMaxTextWidth_);
    const int maxTextWidth = qMax(1, maxOuterWidth - borderAndPadX);

    const QString normalized = normalizeLineBreaks(bubbleText_);
    const QString displayText = injectAsciiSoftBreaks(normalized, fm, maxTextWidth);
    const QString html = buildBubbleHtml(displayText);

    QTextDocument doc;
    doc.setDocumentMargin(0.0);
    doc.setDefaultFont(font());
    doc.setHtml(html);
    const qreal naturalTextWidth = qBound<qreal>(1.0, doc.idealWidth(), static_cast<qreal>(maxTextWidth));
    const int targetOuterWidth = qBound(1, qCeil(naturalTextWidth) + borderAndPadX + 10, maxOuterWidth);
    setMinimumWidth(targetOuterWidth);

    setText(html);
}

void SelectableBubbleLabel::mousePressEvent(QMouseEvent *event)
{
    if (event != nullptr && event->button() == Qt::LeftButton) {
        if (activeBubble_ != nullptr && activeBubble_ != this) {
            activeBubble_->active_ = false;
            activeBubble_->applyBubbleStyle();
        }
        activeBubble_ = this;
        active_ = true;
        setFocus(Qt::MouseFocusReason);
        applyBubbleStyle();
    }
    QLabel::mousePressEvent(event);
}

void SelectableBubbleLabel::focusInEvent(QFocusEvent *event)
{
    if (activeBubble_ != nullptr && activeBubble_ != this) {
        activeBubble_->active_ = false;
        activeBubble_->applyBubbleStyle();
    }
    activeBubble_ = this;
    active_ = true;
    applyBubbleStyle();
    QLabel::focusInEvent(event);
}

void SelectableBubbleLabel::focusOutEvent(QFocusEvent *event)
{
    if (activeBubble_ == this) {
        active_ = false;
        applyBubbleStyle();
    }
    QLabel::focusOutEvent(event);
}

void SelectableBubbleLabel::contextMenuEvent(QContextMenuEvent *event)
{
    QMenu menu(this);
    menu.setStyleSheet(QStringLiteral("QMenu { background: #FCFCFC; }"));
    QAction *copyAction = menu.addAction(QStringLiteral("复制"));
    QAction *selected = menu.exec(event->globalPos());
    if (selected == copyAction) {
        copySelectedOrAll();
    }
}

void SelectableBubbleLabel::keyPressEvent(QKeyEvent *event)
{
    if (event != nullptr && event->matches(QKeySequence::Copy)) {
        copySelectedOrAll();
        event->accept();
        return;
    }
    QLabel::keyPressEvent(event);
}

void SelectableBubbleLabel::applyBubbleStyle()
{
    const QString bg = [this]() {
        if (!active_) {
            return outgoing_ ? QStringLiteral("#cde8ff") : QStringLiteral("#FFFFFF");
        }
        return outgoing_ ? QStringLiteral("#B8D3E5") : QStringLiteral("#E5E5E5");
    }();

    if (outgoing_) {
        setStyleSheet(QStringLiteral(
                          "color:#111111; background:%1;"
                          "border:none; border-radius:10px; padding:%2px %3px;")
                          .arg(bg)
                          .arg(kPadY)
                          .arg(kPadX));
    } else {
        setStyleSheet(QStringLiteral(
                          "color:#111111; background:%1;"
                          "border:%2px solid #e5e7eb; border-radius:10px; padding:%3px %4px;")
                          .arg(bg)
                          .arg(kBorderPx)
                          .arg(kPadY)
                          .arg(kPadX));
    }
}

void SelectableBubbleLabel::copySelectedOrAll() const
{
    const QString selected = selectedText();
    if (!selected.isEmpty()) {
        QApplication::clipboard()->setText(stripSoftBreakPoints(selected));
        return;
    }
    QApplication::clipboard()->setText(stripSoftBreakPoints(bubbleText_));
}