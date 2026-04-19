#pragma once

#include <QLabel>
#include <QPointer>
#include <QSize>

class SelectableBubbleLabel : public QLabel
{
    Q_OBJECT

public:
    explicit SelectableBubbleLabel(QWidget *parent = nullptr);

    void setBubbleText(const QString &text);
    QString bubbleText() const;
    void setOutgoing(bool outgoing);

    void setBubbleMaxTextWidth(int width);

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void focusInEvent(QFocusEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    void applyBubbleStyle();
    void refreshDisplayText();
    void copySelectedOrAll() const;

private:
    QString bubbleText_;
    bool outgoing_ = false;
    bool active_ = false;
    int bubbleMaxTextWidth_ = 0;

    static constexpr int kPadX = 10;
    static constexpr int kPadY = 8;
    static constexpr int kBorderPx = 1;

    static QPointer<SelectableBubbleLabel> activeBubble_;
};