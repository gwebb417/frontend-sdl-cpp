#include "RemoteControl.h"

#include "ProjectMSDLApplication.h"

#include "notifications/DisplayToast.h"

#include <Poco/DigestEngine.h>
#include <Poco/File.h>
#include <Poco/HMACEngine.h>
#include <Poco/JSON/Object.h>
#include <Poco/JSON/Parser.h>
#include <Poco/Path.h>
#include <Poco/RandomStream.h>
#include <Poco/SHA2Engine.h>

#include <Poco/Net/DNS.h>
#include <Poco/Net/HTMLForm.h>
#include <Poco/Net/HTTPBasicCredentials.h>
#include <Poco/Net/HTTPCookie.h>
#include <Poco/Net/HTTPRequestHandler.h>
#include <Poco/Net/HTTPRequestHandlerFactory.h>
#include <Poco/Net/HTTPServer.h>
#include <Poco/Net/HTTPServerParams.h>
#include <Poco/Net/HTTPServerRequest.h>
#include <Poco/Net/HTTPServerResponse.h>
#include <Poco/Net/IPAddress.h>
#include <Poco/Net/NetException.h>
#include <Poco/Net/NetworkInterface.h>
#include <Poco/Net/ServerSocket.h>
#include <Poco/NotificationCenter.h>
#include <Poco/String.h>
#include <Poco/URI.h>
#include <Poco/Util/Application.h>

#include <SDL2/SDL.h>

#include <algorithm>
#include <chrono>
#include <deque>
#include <fstream>
#include <future>
#include <iterator>
#include <mutex>
#include <sstream>
#include <thread>

const char* RemoteControlPage();       // RemoteControlPage.cpp
const char* RemoteControlSignInPage(); // RemoteControlPage.cpp

struct RemoteControl::Shared {
    std::mutex mutex;
    /**
     * @brief A queued command and where its result goes. The request handler waits for the result.
     * If the entry is dropped without a result (server stopped), the handler gets an error instead of waiting.
     */
    struct Pending {
        Command command;
        std::shared_ptr<std::promise<RemoteControl::Result>> result;
    };
    std::deque<Pending> queue;
    std::string statusJson{"{}"};
    bool requireAuthentication{false};
    std::string password;
    /**
     * Value of the sign-in cookie: HMAC of the password with a random key saved in the user data folder.
     * It stays the same across restarts, so devices stay signed in, and changes with the password, which
     * signs out all devices. The cookie doesn't reveal the password.
     */
    std::string sessionToken;

    std::mutex signInMutex; //!< Only one sign-in attempt at a time, each failed one takes a second.

    // The page layout (Edit layout mode), saved by the page and shared by all devices.
    std::mutex layoutMutex;
    std::string layoutPath;      //!< remote-layout.json in the user data folder.
    uint64_t layoutRevision{0};  //!< Changes on every save, so open pages reload the layout.
};

namespace {

constexpr size_t MaxQueuedCommands{64};
constexpr std::streamsize MaxLayoutBytes{64 * 1024};
constexpr std::streamsize MaxSignInBytes{4096};
constexpr int SessionDays{400}; //!< Browsers keep cookies at most 400 days.
const std::string SessionCookie{"projectm_remote"};

/**
 * @brief Reads the random key for the sign-in cookie from the user data folder, or creates it.
 * If it can't be saved, a new key is used, and devices have to sign in again after a restart.
 */
std::string SessionKey(const std::string& path)
{
    {
        std::ifstream file(path, std::ios::binary);
        std::string key;
        if (file && std::getline(file, key) && key.size() >= 32)
        {
            return key;
        }
    }

    Poco::RandomInputStream random;
    unsigned char bytes[32];
    random.read(reinterpret_cast<char*>(bytes), sizeof(bytes));
    std::string key = Poco::DigestEngine::digestToHex(Poco::DigestEngine::Digest(bytes, bytes + sizeof(bytes)));

    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file << key << "\n";
    return key;
}

std::string SessionToken(const std::string& key, const std::string& password)
{
    Poco::HMACEngine<Poco::SHA2Engine256> hmac(key);
    hmac.update("projectM remote session\n" + password);
    return Poco::DigestEngine::digestToHex(hmac.digest());
}

/**
 * @brief Compares without stopping at the first difference, so response times don't reveal the password.
 */
bool SecureEquals(const std::string& a, const std::string& b)
{
    unsigned char difference = a.size() == b.size() ? 0 : 1;
    size_t length = std::max(a.size(), b.size());
    for (size_t i = 0; i < length; i++)
    {
        char charA = i < a.size() ? a[i] : 0;
        char charB = i < b.size() ? b[i] : 0;
        difference |= static_cast<unsigned char>(charA ^ charB);
    }
    return difference == 0;
}

/**
 * @brief Accepts IP addresses, "localhost" and this computer's name as the Host header. Blocks pages from
 *        other sites that make their own domain name point to this computer ("DNS rebinding").
 */
bool HostAllowed(const std::string& hostHeader)
{
    std::string host = hostHeader;
    if (!host.empty() && host[0] == '[')
    {
        // IPv6 literal, "[::1]:8765"
        auto end = host.find(']');
        host = end == std::string::npos ? host : host.substr(1, end - 1);
    }
    else
    {
        auto colon = host.rfind(':');
        if (colon != std::string::npos)
        {
            host = host.substr(0, colon);
        }
    }

    host = Poco::toLower(host);
    if (host.empty())
    {
        return false;
    }

    Poco::Net::IPAddress address;
    if (host == "localhost" || Poco::Net::IPAddress::tryParse(host, address))
    {
        return true;
    }

    try
    {
        auto computerName = Poco::toLower(Poco::Net::DNS::hostName());
        return host == computerName || host == computerName + ".local" || host == computerName + ".lan";
    }
    catch (const Poco::Exception&)
    {
        return false;
    }
}

void SendText(Poco::Net::HTTPServerResponse& response, Poco::Net::HTTPResponse::HTTPStatus status,
              const std::string& contentType, const std::string& body)
{
    response.setStatus(status);
    response.setContentType(contentType);
    response.set("Cache-Control", "no-store");
    response.set("X-Content-Type-Options", "nosniff");
    response.setContentLength(static_cast<std::streamsize>(body.size()));
    response.send() << body;
}

class RequestHandler : public Poco::Net::HTTPRequestHandler
{
public:
    explicit RequestHandler(std::shared_ptr<RemoteControl::Shared> shared)
        : _shared(std::move(shared))
    {
    }

    void handleRequest(Poco::Net::HTTPServerRequest& request, Poco::Net::HTTPServerResponse& response) override
    {
        using Status = Poco::Net::HTTPResponse::HTTPStatus;

        if (!HostAllowed(request.getHost()))
        {
            SendText(response, Status::HTTP_FORBIDDEN, "text/plain", "Forbidden");
            return;
        }

        Poco::URI uri(request.getURI());
        const auto& path = uri.getPath();
        const auto& method = request.getMethod();

        if (path == "/signin")
        {
            HandleSignIn(request, response);
            return;
        }

        if (!Authenticated(request))
        {
            if (path.rfind("/api/", 0) == 0)
            {
                // No WWW-Authenticate header, so browsers don't show their password popup. The page reloads
                // and shows the sign-in page instead.
                SendText(response, Status::HTTP_UNAUTHORIZED, "application/json", R"({"ok":false,"error":"Sign in again"})");
            }
            else
            {
                SendSignInPage(response, Status::HTTP_OK, "");
            }
            return;
        }

        if (method == Poco::Net::HTTPRequest::HTTP_GET && (path == "/" || path == "/index.html"))
        {
            SendText(response, Status::HTTP_OK, "text/html; charset=utf-8", RemoteControlPage());
            return;
        }

        if (method == Poco::Net::HTTPRequest::HTTP_GET && path == "/api/status")
        {
            std::string status;
            {
                std::lock_guard<std::mutex> lock(_shared->mutex);
                status = _shared->statusJson;
            }
            uint64_t revision;
            {
                std::lock_guard<std::mutex> lock(_shared->layoutMutex);
                revision = _shared->layoutRevision;
            }
            // Added here, the status itself is built on the main thread.
            if (status.size() > 2 && status.back() == '}')
            {
                status.insert(status.size() - 1, ",\"layoutRevision\":" + std::to_string(revision));
            }
            SendText(response, Status::HTTP_OK, "application/json", status);
            return;
        }

        if (path == "/api/layout")
        {
            HandleLayout(request, response);
            return;
        }

        const std::string apiPrefix = "/api/";
        if (method == Poco::Net::HTTPRequest::HTTP_POST && path.rfind(apiPrefix, 0) == 0 && path.size() > apiPrefix.size())
        {
            // Browsers only send custom headers to other sites after asking permission (CORS preflight),
            // which this server never grants. So web pages from other sites can't send commands.
            if (request.get("X-ProjectM", "") != "1")
            {
                SendText(response, Status::HTTP_FORBIDDEN, "text/plain", "Missing X-ProjectM header");
                return;
            }

            RemoteControl::Command command;
            command.action = path.substr(apiPrefix.size());
            for (const auto& parameter : uri.getQueryParameters())
            {
                if (parameter.first == "value")
                {
                    command.value = parameter.second.substr(0, 256);
                }
                else if (parameter.first == "smooth")
                {
                    command.smooth = parameter.second == "1" || parameter.second == "true";
                }
            }

            auto promise = std::make_shared<std::promise<RemoteControl::Result>>();
            auto future = promise->get_future();
            {
                std::lock_guard<std::mutex> lock(_shared->mutex);
                if (_shared->queue.size() >= MaxQueuedCommands)
                {
                    SendText(response, Status::HTTP_SERVICE_UNAVAILABLE, "application/json", R"({"ok":false,"error":"Busy, try again"})");
                    return;
                }
                _shared->queue.push_back({std::move(command), std::move(promise)});
            }

            // The main thread runs it within one frame, unless it's busy (e.g. loading a preset).
            Poco::JSON::Object answer;
            if (future.wait_for(std::chrono::seconds(3)) != std::future_status::ready)
            {
                answer.set("ok", false);
                answer.set("error", "projectM didn't answer in time");
            }
            else
            {
                try
                {
                    auto result = future.get();
                    answer.set("ok", result.ok);
                    answer.set(result.ok ? "message" : "error", result.message);
                }
                catch (const std::exception&)
                {
                    answer.set("ok", false);
                    answer.set("error", "Remote control stopped");
                }
            }
            std::ostringstream json;
            answer.stringify(json);
            SendText(response, Status::HTTP_OK, "application/json", json.str());
            return;
        }

        SendText(response, Status::HTTP_NOT_FOUND, "text/plain", "Not found");
    }

private:
    void SendSignInPage(Poco::Net::HTTPServerResponse& response, Poco::Net::HTTPResponse::HTTPStatus status, const std::string& message)
    {
        std::string page = RemoteControlSignInPage();
        auto placeholder = page.find("{{message}}");
        if (placeholder != std::string::npos)
        {
            page.replace(placeholder, 11, message.empty() ? "" : "<p class=\"error\" role=\"alert\">" + message + "</p>");
        }
        SendText(response, status, "text/html; charset=utf-8", page);
    }

    /**
     * @brief The sign-in form (POST /signin). With the right password, sets the cookie that keeps the device
     * signed in and goes to the remote page.
     */
    void HandleSignIn(Poco::Net::HTTPServerRequest& request, Poco::Net::HTTPServerResponse& response)
    {
        using Status = Poco::Net::HTTPResponse::HTTPStatus;

        std::string token;
        bool required;
        {
            std::lock_guard<std::mutex> lock(_shared->mutex);
            required = _shared->requireAuthentication;
            token = _shared->sessionToken;
        }

        if (request.getMethod() != Poco::Net::HTTPRequest::HTTP_POST || !required)
        {
            response.redirect("/", Status::HTTP_SEE_OTHER);
            return;
        }

        std::string body(static_cast<size_t>(MaxSignInBytes + 1), '\0');
        request.stream().read(&body[0], MaxSignInBytes + 1);
        body.resize(static_cast<size_t>(request.stream().gcount()));
        if (static_cast<std::streamsize>(body.size()) > MaxSignInBytes)
        {
            SendText(response, Status::HTTP_REQUEST_ENTITY_TOO_LARGE, "text/plain", "Too large");
            return;
        }

        std::string password;
        try
        {
            Poco::Net::HTMLForm form;
            form.read(body); // application/x-www-form-urlencoded
            password = form.get("password", "");
        }
        catch (const Poco::Exception&)
        {
        }

        bool correct;
        {
            // One attempt at a time, and a wrong password costs a second: guessing it takes far too long.
            std::lock_guard<std::mutex> lock(_shared->signInMutex);
            correct = PasswordCorrect(password);
            if (!correct)
            {
                std::this_thread::sleep_for(std::chrono::seconds(1));
            }
        }

        if (!correct)
        {
            SendSignInPage(response, Status::HTTP_UNAUTHORIZED, password.empty() ? "Enter the password." : "Wrong password.");
            return;
        }

        Poco::Net::HTTPCookie cookie(SessionCookie, token);
        cookie.setPath("/");
        cookie.setMaxAge(SessionDays * 24 * 60 * 60);
        cookie.setHttpOnly(true);
        cookie.setSameSite(Poco::Net::HTTPCookie::SAME_SITE_LAX);
        response.addCookie(cookie);
        response.redirect("/", Status::HTTP_SEE_OTHER);
    }

    bool PasswordCorrect(const std::string& entered) const
    {
        std::string password;
        {
            std::lock_guard<std::mutex> lock(_shared->mutex);
            password = _shared->password;
        }
        return !password.empty() && SecureEquals(entered, password);
    }

    /**
     * @brief GET returns the saved page layout ("{}" if none), POST saves it ("{}" resets to the default).
     * Handled here on the server thread: only a file is read or written, projectM isn't touched.
     */
    void HandleLayout(Poco::Net::HTTPServerRequest& request, Poco::Net::HTTPServerResponse& response)
    {
        using Status = Poco::Net::HTTPResponse::HTTPStatus;
        const auto& method = request.getMethod();

        if (method == Poco::Net::HTTPRequest::HTTP_GET)
        {
            std::string layout{"{}"};
            {
                std::lock_guard<std::mutex> lock(_shared->layoutMutex);
                std::ifstream file(_shared->layoutPath, std::ios::binary);
                if (file)
                {
                    std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
                    if (!content.empty())
                    {
                        layout = content;
                    }
                }
            }
            SendText(response, Status::HTTP_OK, "application/json", layout);
            return;
        }

        if (method != Poco::Net::HTTPRequest::HTTP_POST)
        {
            SendText(response, Status::HTTP_METHOD_NOT_ALLOWED, "text/plain", "Method not allowed");
            return;
        }
        if (request.get("X-ProjectM", "") != "1")
        {
            SendText(response, Status::HTTP_FORBIDDEN, "text/plain", "Missing X-ProjectM header");
            return;
        }

        // Read at most MaxLayoutBytes + 1, so a too large body is detected without reading it all.
        std::string body(static_cast<size_t>(MaxLayoutBytes + 1), '\0');
        request.stream().read(&body[0], MaxLayoutBytes + 1);
        body.resize(static_cast<size_t>(request.stream().gcount()));
        if (static_cast<std::streamsize>(body.size()) > MaxLayoutBytes)
        {
            SendText(response, Status::HTTP_REQUEST_ENTITY_TOO_LARGE, "application/json", R"({"ok":false,"error":"too large"})");
            return;
        }

        bool reset{false};
        try
        {
            Poco::JSON::Parser parser;
            auto parsed = parser.parse(body);
            auto object = parsed.extract<Poco::JSON::Object::Ptr>();
            if (!object)
            {
                throw Poco::Exception("not an object");
            }
            reset = object->size() == 0;
        }
        catch (const std::exception&)
        {
            SendText(response, Status::HTTP_BAD_REQUEST, "application/json", R"({"ok":false,"error":"invalid layout"})");
            return;
        }

        bool saved{false};
        {
            std::lock_guard<std::mutex> lock(_shared->layoutMutex);
            try
            {
                if (reset)
                {
                    Poco::File file(_shared->layoutPath);
                    if (file.exists())
                    {
                        file.remove();
                    }
                    saved = true;
                }
                else
                {
                    // Written to a temporary file first, so a crash never leaves half a layout.
                    std::string temporaryPath = _shared->layoutPath + ".tmp";
                    {
                        std::ofstream file(temporaryPath, std::ios::binary | std::ios::trunc);
                        file << body;
                        saved = static_cast<bool>(file);
                    }
                    if (saved)
                    {
                        Poco::File(temporaryPath).renameTo(_shared->layoutPath);
                    }
                }
            }
            catch (const Poco::Exception&)
            {
                saved = false;
            }
            if (saved)
            {
                _shared->layoutRevision++;
            }
        }

        if (!saved)
        {
            SendText(response, Status::HTTP_INTERNAL_SERVER_ERROR, "application/json", R"({"ok":false,"error":"could not save"})");
            return;
        }
        SendText(response, Status::HTTP_OK, "application/json", R"({"ok":true})");
    }

    bool Authenticated(const Poco::Net::HTTPServerRequest& request) const
    {
        std::string password;
        std::string token;
        {
            std::lock_guard<std::mutex> lock(_shared->mutex);
            if (!_shared->requireAuthentication)
            {
                return true;
            }
            password = _shared->password;
            token = _shared->sessionToken;
        }

        // Signed in on the sign-in page.
        Poco::Net::NameValueCollection cookies;
        request.getCookies(cookies);
        if (!token.empty() && SecureEquals(cookies.get(SessionCookie, ""), token))
        {
            return true;
        }

        // The password sent with every request (HTTP Basic authentication), for scripts and other programs.
        if (!request.hasCredentials())
        {
            return false;
        }

        try
        {
            // Any user name, only the password counts.
            Poco::Net::HTTPBasicCredentials credentials(request);
            return SecureEquals(credentials.getPassword(), password);
        }
        catch (const Poco::Exception&)
        {
            return false;
        }
    }

    std::shared_ptr<RemoteControl::Shared> _shared;
};

class RequestHandlerFactory : public Poco::Net::HTTPRequestHandlerFactory
{
public:
    explicit RequestHandlerFactory(std::shared_ptr<RemoteControl::Shared> shared)
        : _shared(std::move(shared))
    {
    }

    Poco::Net::HTTPRequestHandler* createRequestHandler(const Poco::Net::HTTPServerRequest&) override
    {
        return new RequestHandler(_shared);
    }

private:
    std::shared_ptr<RemoteControl::Shared> _shared;
};

void Toast(const std::string& message)
{
    Poco::NotificationCenter::defaultCenter().postNotification(new Notification::DisplayToast(message));
}

} // namespace

bool RemoteControl::Settings::operator==(const Settings& other) const
{
    return enabled == other.enabled && port == other.port && allowOtherDevices == other.allowOtherDevices && password == other.password;
}

RemoteControl::RemoteControl()
    : _shared(std::make_shared<Shared>())
{
}

RemoteControl::~RemoteControl()
{
    Stop();
}

RemoteControl::Settings RemoteControl::ReadSettings()
{
    auto& config = Poco::Util::Application::instance().config();
    Settings settings;
    settings.enabled = config.getBool("remote.enabled", false);
    settings.port = std::clamp(config.getInt("remote.port", DefaultPort), 1, 65535);
    settings.allowOtherDevices = config.getBool("remote.allowOtherDevices", false);
    settings.password = config.getString("remote.password", "");
    return settings;
}

std::vector<std::string> RemoteControl::Urls()
{
    auto settings = ReadSettings();
    auto port = std::to_string(settings.port);

    std::vector<std::string> urls{"http://127.0.0.1:" + port};
    if (!settings.allowOtherDevices)
    {
        return urls;
    }

    try
    {
        for (const auto& networkInterface : Poco::Net::NetworkInterface::list(true, true))
        {
            const auto& address = networkInterface.address();
            if (address.family() == Poco::Net::IPAddress::IPv4 && !address.isLoopback() && !address.isLinkLocal())
            {
                auto url = "http://" + address.toString() + ":" + port;
                if (std::find(urls.begin(), urls.end(), url) == urls.end())
                {
                    urls.push_back(url);
                }
            }
        }
    }
    catch (const Poco::Exception&)
    {
    }
    return urls;
}

void RemoteControl::Start(const Settings& settings)
{
    if (settings.allowOtherDevices && settings.password.empty())
    {
        poco_warning(_logger, "Remote control not started: \"Allow Other Devices\" needs a password.");
        Toast("Remote control: set a password to allow other devices");
        return;
    }

    try
    {
        // 127.0.0.1 only accepts connections from this computer. 0.0.0.0 accepts them from the network.
        Poco::Net::SocketAddress address(settings.allowOtherDevices ? "0.0.0.0" : "127.0.0.1", static_cast<Poco::UInt16>(settings.port));
        Poco::Net::ServerSocket socket;
#ifdef _WIN32
        // On Windows, reusing the address would let two programs use the same port.
        constexpr bool reuseAddress{false};
#else
        // Without this, the port stays blocked for about a minute after a restart or a settings change,
        // until the system has forgotten the old connections. A port in use by another program still fails.
        constexpr bool reuseAddress{true};
#endif
        socket.bind(address, reuseAddress, false);
        socket.listen(16);

        {
            std::lock_guard<std::mutex> lock(_shared->mutex);
            _shared->requireAuthentication = settings.allowOtherDevices;
            _shared->password = settings.password;
            _shared->sessionToken.clear();
            if (settings.allowOtherDevices)
            {
                auto keyPath = Poco::Path(ProjectMSDLApplication::instance().UserDataDir()).setFileName("remote-session.key").toString();
                _shared->sessionToken = SessionToken(SessionKey(keyPath), settings.password);
            }
            _shared->queue.clear();
        }
        {
            std::lock_guard<std::mutex> lock(_shared->layoutMutex);
            _shared->layoutPath = Poco::Path(ProjectMSDLApplication::instance().UserDataDir()).setFileName("remote-layout.json").toString();
            // Different after every start, so pages that stayed open load the layout again.
            _shared->layoutRevision = SDL_GetTicks64() * 1000;
        }

        auto* params = new Poco::Net::HTTPServerParams;
        params->setMaxThreads(4);
        params->setMaxQueued(16);
        params->setTimeout(Poco::Timespan(10, 0));
        params->setServerName("projectM");

        _server = std::make_unique<Poco::Net::HTTPServer>(new RequestHandlerFactory(_shared), socket, params);
        _server->start();

        poco_information_f2(_logger, "Remote control running on port %d (%s).", settings.port,
                            std::string(settings.allowOtherDevices ? "other devices allowed, password required" : "this computer only"));
        auto urls = Urls();
        Toast("Remote control on: " + (urls.size() > 1 ? urls[1] : urls[0]));
    }
    catch (const Poco::Exception& ex)
    {
        _server.reset();
        poco_error_f2(_logger, "Could not start the remote control on port %d: %s", settings.port, ex.displayText());
        Toast("Remote control: could not use port " + std::to_string(settings.port) + " (in use by another program?)");
    }
}

void RemoteControl::Stop()
{
    // Dropping the queued commands wakes the request handlers waiting for their results.
    {
        std::lock_guard<std::mutex> lock(_shared->mutex);
        _shared->queue.clear();
    }
    if (_server)
    {
        _server->stopAll(true);
        _server.reset();
        poco_information(_logger, "Remote control stopped.");
    }
}

void RemoteControl::Update(const std::function<std::string()>& buildStatus, const std::function<Result(const Command&)>& execute)
{
    auto settings = ReadSettings();
    if (_firstUpdate || !(settings == _applied))
    {
        bool wasRunning = _server != nullptr;
        Stop();
        _applied = settings;
        _firstUpdate = false;
        if (settings.enabled)
        {
            Start(settings);
        }
        else if (wasRunning)
        {
            Toast("Remote control off");
        }
    }

    if (!_server)
    {
        return;
    }

    std::deque<Shared::Pending> commands;
    {
        std::lock_guard<std::mutex> lock(_shared->mutex);
        commands.swap(_shared->queue);
    }

    for (auto& pending : commands)
    {
        Result result;
        try
        {
            result = execute(pending.command);
        }
        catch (const std::exception& ex)
        {
            result = {false, ex.what()};
        }
        pending.result->set_value(result);
    }

    // The status is read by the page about once per second, so refreshing it 4 times per second is plenty.
    // Right after a command, refresh it immediately so the page shows the result.
    auto now = SDL_GetTicks64();
    if (!commands.empty() || now - _lastStatusTicks >= 250)
    {
        _lastStatusTicks = now;
        auto status = buildStatus();
        std::lock_guard<std::mutex> lock(_shared->mutex);
        _shared->statusJson = std::move(status);
    }
}
