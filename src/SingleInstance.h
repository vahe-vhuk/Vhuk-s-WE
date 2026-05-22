#pragma once

#include <QObject>
#include <QString>

class QLocalServer;

class SingleInstance : public QObject
{
    Q_OBJECT

public:
    explicit SingleInstance(const QString &key, QObject *parent = nullptr);

    bool notifyRunningInstance(const QString &message);
    bool startServer();

signals:
    void messageReceived(const QString &message);

private:
    QString m_key;
    QLocalServer *m_server = nullptr;
};

