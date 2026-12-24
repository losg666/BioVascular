#include "Workbench.h"
#include "McpTools.h"
#include <QJsonDocument>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QStatusBar>
#include <QPointer>
#include <QScopedValueRollback>

static const QString version = "2025-06-18";

class McpServer final : public QTcpServer, public Workbench
{
public:
    McpServer(const WorkbenchContext& context, QByteArray token) : tools(context), token(token)
    {
        connect(this, &QTcpServer::newConnection, this, &McpServer::acceptClient);
    }
    void meshReplaced(MeshOrigin origin) override { tools.origin = origin; }
    void meshEdited() override {}
    bool activatePage(int) override { return false; }

private:
    McpTools tools;
    QByteArray token;
    bool busy = false;

    QJsonObject dispatch(const QJsonObject& request)
    {
        const auto id = request.value("id");
        const auto method = request.value("method").toString();
        QJsonObject response{{"jsonrpc", "2.0"}, {"id", id.isUndefined() ? QJsonValue::Null : id}};
        const auto error = [&](int code, QString message) {
            response.insert("error", QJsonObject{{"code", code}, {"message", message}});
            return response;
        };
        if (request.value("jsonrpc") != "2.0" || method.isEmpty() ||
            (!id.isUndefined() && !id.isString() && !id.isDouble()))
            return error(-32600, "Invalid request");
        if (id.isUndefined())
            return {};
        const auto params = request.value("params").toObject();
        QJsonObject result;
        if (method == "initialize")
        {
            result = {{"protocolVersion", version}, {"capabilities", QJsonObject{{"tools", QJsonObject{}}}},
                      {"serverInfo", QJsonObject{{"name", "BioVascular"}, {"version", "1.0"}}}};
        }
        else if (method == "tools/list")
            result.insert("tools", tools.list);
        else if (method == "tools/call")
        {
            const QString name = params.value("name").toString();
            if (name.isEmpty() || (params.contains("arguments") && !params.value("arguments").isObject()))
                return error(-32602, "Expected tool name and argument object");
            QString description;
            try
            {
                // The coupling progress dialog pumps Qt events during a solve.
                if (busy && name != "get_solver_status")
                    throw std::runtime_error("Another tool is running.");
                QScopedValueRollback<bool> guard(busy, true);
                const auto output = tools.call(name, params.value("arguments").toObject());
                result.insert("structuredContent", output);
                description = QString::fromUtf8(QJsonDocument(output).toJson(QJsonDocument::Compact));
            }
            catch (const std::invalid_argument& e)
            {
                return error(-32602, QString::fromUtf8(e.what()));
            }
            catch (const std::exception& e)
            {
                description = QString::fromUtf8(e.what());
                result.insert("isError", true);
            }
            result.insert("content", QJsonArray{QJsonObject{{"type", "text"}, {"text", description}}});
        }
        else if (method != "ping")
            return error(-32601, "Method not found");
        response.insert("result", result);
        return response;
    }

    static void reply(QTcpSocket* socket, QByteArray status, QByteArray body = {})
    {
        socket->write("HTTP/1.1 " + status + "\r\nConnection: close\r\nContent-Type: application/json\r\n"
                      "Allow: POST\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
        socket->disconnectFromHost();
    }

    void acceptClient()
    {
        auto* socket = nextPendingConnection();
        socket->setReadBufferSize(81921);
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        connect(socket, &QTcpSocket::readyRead, this, &McpServer::receive);
        QTimer::singleShot(10000, socket, [socket] {
            if (!socket->property("processing").toBool())
                socket->abort();
        });
    }

    void receive()
    {
        QPointer<QTcpSocket> socket = qobject_cast<QTcpSocket*>(sender());
        if (socket->property("processing").toBool())
            return;
        // One bounded HTTP request per connection. Wait for fragmented headers and body.
        const auto bytes = socket->peek(81921);
        const int end = bytes.indexOf("\r\n\r\n");
        if (end > 16384 || (end < 0 && bytes.size() > 16384))
            return reply(socket, "431 Headers Too Large");
        if (end < 0)
            return;
        auto lines = bytes.left(end).split('\n');
        const auto start = lines.takeFirst().trimmed().split(' ');
        if (start.size() != 3 || start[2] != "HTTP/1.1")
            return reply(socket, "400 Bad Request");
        if (start[1] != "/mcp")
            return reply(socket, "404 Not Found");
        QHash<QByteArray, QByteArray> headers;
        for (const auto& line : lines)
        {
            const int colon = line.indexOf(':');
            const auto key = line.left(colon).trimmed().toLower();
            if (colon <= 0 || headers.contains(key))
                return reply(socket, "400 Bad Request");
            headers.insert(key, line.mid(colon + 1).trimmed());
        }
        const auto host = "127.0.0.1:" + QByteArray::number(serverPort());
        if (headers["host"] != host || (headers.contains("origin") && headers["origin"] != "http://" + host))
            return reply(socket, "403 Forbidden");
        if (headers["authorization"] != "Bearer " + token)
            return reply(socket, "401 Unauthorized");
        if (start[0] != "POST")
            return reply(socket, "405 Method Not Allowed");
        if (headers["content-type"].split(';').first().trimmed().toLower() != "application/json")
            return reply(socket, "415 Unsupported Media Type");
        bool ok = false;
        const int length = headers["content-length"].toInt(&ok);
        if (!ok || length < 0 || headers.contains("transfer-encoding") ||
            (headers.contains("mcp-protocol-version") && headers["mcp-protocol-version"] != version.toLatin1()))
            return reply(socket, "400 Bad Request");
        if (length > 65536)
            return reply(socket, "413 Payload Too Large");
        if (bytes.size() < end + 4 + length)
            return;

        socket->setProperty("processing", true);
        const auto doc = QJsonDocument::fromJson(bytes.mid(end + 4, length));
        if (doc.isNull())
            return reply(socket, "400 Bad Request", R"({"jsonrpc":"2.0","id":null,"error":{"code":-32700,"message":"Parse error"}})");
        const auto response = dispatch(doc.object());
        if (!socket)
            return;
        if (response.isEmpty())
            return reply(socket, "202 Accepted");
        reply(socket, "200 OK", QJsonDocument(response).toJson(QJsonDocument::Compact));
    }
};

class McpPlugin final : public QObject, public WorkbenchPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID WorkbenchPlugin_iid)
    Q_INTERFACES(WorkbenchPlugin)
public:
    std::unique_ptr<Workbench> create(const WorkbenchContext& context) override
    {
        const auto port = qgetenv("BIOVASCULAR_MCP_PORT");
        if (port.isEmpty())
            return {};
        const auto token = qgetenv("BIOVASCULAR_MCP_TOKEN");
        const auto number = port.toUShort();
        if (!number || token.size() < 32)
        {
            qWarning("MCP disabled: set a valid port and a token of at least 32 bytes.");
            return {};
        }
        auto server = std::make_unique<McpServer>(context, token);
        if (!server->listen(QHostAddress::LocalHost, number))
        {
            qWarning("MCP listen failed: %s", qPrintable(server->errorString()));
            return {};
        }
        context.status->showMessage(QString("MCP http://127.0.0.1:%1/mcp").arg(number), 10000);
        return server;
    }
};

#include "McpPlugin.moc"
