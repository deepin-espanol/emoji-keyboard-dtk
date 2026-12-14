#pragma once

#include <QList>
#include <QObject>

// Most recently used emoji (max 50), persisted as a JSON list of short codes.
class RecentStore : public QObject
{
    Q_OBJECT
public:
    static RecentStore *instance();

    const QList<int> &items() const { return m_items; }
    void push(int emojiIndex);

Q_SIGNALS:
    void changed();

private:
    explicit RecentStore(QObject *parent = nullptr);
    void save() const;

    QList<int> m_items;
};
