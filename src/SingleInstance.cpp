#include "SingleInstance.h"

#include <QLocalServer>
#include <QLocalSocket>

SingleInstance::SingleInstance(const QString &key, QObject *parent)
    : QObject(parent)
    , m_key(key)
{
}

bool SingleInstance::notifyRunningInstance(const QString &message)
{
    QLocalSocket socket;
    socket.connectToServer(m_key, QIODevice::WriteOnly);
    if (!socket.waitForConnected(180)) {
        return false;
    }

    socket.write(message.toUtf8());
    socket.flush();
    socket.waitForBytesWritten(180);
    socket.disconnectFromServer();
    return true;
}

bool SingleInstance::startServer()
{
    if (m_server) {
        return true;
    }

    QLocalServer::removeServer(m_key);
    m_server = new QLocalServer(this);
    connect(m_server, &QLocalServer::newConnection, this, [this]() {
        while (QLocalSocket *client = m_server->nextPendingConnection()) {
            connect(client, &QLocalSocket::readyRead, this, [this, client]() {
                emit messageReceived(QString::fromUtf8(client->readAll()));
            });
            connect(client, &QLocalSocket::disconnected, client, &QObject::deleteLater);
        }
    });

    return m_server->listen(m_key);
}

