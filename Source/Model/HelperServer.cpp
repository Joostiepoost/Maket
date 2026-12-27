// HelperServer.cpp — see HelperServer.h.

#include "HelperServer.h"

#include <string>

#if ! JUCE_WINDOWS
 #include <sys/socket.h>
 #include <sys/types.h>
 #include <cerrno>
#endif

namespace maket::helper
{

// --- The address -------------------------------------------------------------------------------

namespace
{
    /** This Mac, or a computer of the home network: the addresses set apart for that, a name ending in .local, or a
        name of one word. */
    bool isNearby (const juce::String& host)
    {
        if (host.containsOnly ("0123456789."))
        {
            const auto parts = juce::StringArray::fromTokens (host, ".", "");
            if (parts.size() != 4) return false;
            for (const auto& part : parts)
                if (part.isEmpty() || part.length() > 3 || part.getIntValue() > 255) return false;
            const int a = parts[0].getIntValue(), b = parts[1].getIntValue();
            return a == 127 || a == 10 || (a == 172 && b >= 16 && b <= 31) || (a == 192 && b == 168) || (a == 169 && b == 254);
        }
        return ! host.containsChar ('.') || host.endsWithIgnoreCase (".local");
    }
}

juce::Result readAddress (const juce::String& typed, Address& address)
{
    address = {};
    auto text = typed.trim();
    if (text.startsWithIgnoreCase ("https://"))
        return juce::Result::fail ("An address that begins with https is one on the internet: the helper talks to this Mac and the home network only, as in 127.0.0.1:11434.");
    if (text.startsWithIgnoreCase ("http://")) text = text.substring (7);

    auto place = text.upToFirstOccurrenceOf ("/", false, false);
    auto path = text.substring (place.length()).trimCharactersAtEnd ("/");
    for (const auto* end : { "/chat/completions", "/v1" })
        if (path.endsWithIgnoreCase (end)) path = path.dropLastCharacters ((int) juce::String (end).length());

    const auto host = place.upToFirstOccurrenceOf (":", false, false).toLowerCase();
    const auto port = place.fromFirstOccurrenceOf (":", false, false);
    const juce::String letters ("abcdefghijklmnopqrstuvwxyz0123456789-");
    if (host.isEmpty() || ! host.containsOnly (letters + ".") || ! path.containsOnly (letters + "ABCDEFGHIJKLMNOPQRSTUVWXYZ/._"))
        return juce::Result::fail ("The address of a model server is a computer and a port, such as 127.0.0.1:11434.");
    if (port.isEmpty() || ! port.containsOnly ("0123456789") || port.length() > 5 || port.getIntValue() < 1 || port.getIntValue() > 65535)
        return juce::Result::fail ("The address needs the port the model server listens on, such as 127.0.0.1:11434 (Ollama), :1234 (LM Studio) or :8000 (oMLX).");
    if (! isNearby (host))
        return juce::Result::fail ("\"" + host + "\" is not this Mac and not in the home network: the helper talks to those only, so that nothing leaves your machines.");

    // (The name localhost can stand for two addresses, and the servers listen on this one.)
    address.host = host == "localhost" ? juce::String ("127.0.0.1") : host;
    address.port = port.getIntValue();
    address.path = path;
    return juce::Result::ok();
}

// --- The talk over a socket --------------------------------------------------------------------

namespace
{
    enum class End { done, stopped, timeUp, failed };

    /** Takes an HTTP answer in as its bytes arrive: the status, the headers, and the body without its chunk marks. */
    struct Incoming
    {
        juce::MemoryBlock raw;
        size_t at = 0;              // how much of `raw` was taken
        bool headed = false, chunked = false, complete = false, events = false, broken = false;
        int status = 0;
        juce::int64 length = -1, taken = 0;
        juce::int64 chunkLeft = 0;  // 0: a chunk's size comes next
        bool chunkEnds = false;     // the empty line behind a chunk comes next
        std::string body;

        const char* here() const    { return static_cast<const char*> (raw.getData()) + at; }
        size_t left() const         { return raw.getSize() - at; }

        bool takeLine (juce::String& line)
        {
            const auto* p = here();
            for (size_t i = 0; i < left(); ++i)
                if (p[i] == '\n')
                {
                    line = juce::String::fromUTF8 (p, (int) i).trimEnd();
                    at += i + 1;
                    return true;
                }
            return false;
        }

        void add (const void* data, size_t count)
        {
            raw.append (data, count);
            juce::String line;
            while (! headed)
            {
                if (! takeLine (line)) { if (left() > 100000) broken = true; return; }
                if (status == 0)
                {
                    status = line.startsWithIgnoreCase ("HTTP/") ? line.fromFirstOccurrenceOf (" ", false, false).getIntValue() : 0;
                    if (status == 0) { broken = true; return; }
                }
                else if (line.isEmpty())
                {
                    if (status >= 100 && status < 200) { status = 0; continue; }      // ("go on", before the real answer)
                    headed = true;
                }
                else
                {
                    const auto key = line.upToFirstOccurrenceOf (":", false, false).trim().toLowerCase();
                    const auto value = line.fromFirstOccurrenceOf (":", false, false).trim();
                    if (key == "content-length") length = value.getLargeIntValue();
                    else if (key == "transfer-encoding") chunked = value.containsIgnoreCase ("chunked");
                    else if (key == "content-type") events = value.containsIgnoreCase ("event-stream");
                }
            }
            if (! chunked)
            {
                body.append (here(), left());
                taken += (juce::int64) left();
                at = raw.getSize();
                if (length >= 0 && taken >= length) complete = true;
            }
            while (chunked && ! complete)
            {
                if (chunkEnds) { if (! takeLine (line)) break; chunkEnds = false; }
                if (chunkLeft == 0)
                {
                    if (! takeLine (line)) break;
                    const auto size = line.upToFirstOccurrenceOf (";", false, false).trim();
                    if (size.isEmpty() || ! size.containsOnly ("0123456789abcdefABCDEF") || size.length() > 8) { broken = true; return; }
                    chunkLeft = size.getHexValue64();
                    if (chunkLeft == 0) { complete = true; break; }
                }
                const auto n = (size_t) juce::jmin (chunkLeft, (juce::int64) left());
                if (n == 0) break;
                body.append (here(), n);
                at += n;
                chunkLeft -= (juce::int64) n;
                if (chunkLeft == 0) chunkEnds = true;
            }
            if (at > 65536) { raw.removeSection (0, at); at = 0; }
        }
    };

    bool sendAll (juce::StreamingSocket& socket, const char* data, size_t size, const std::atomic<bool>& stop)
    {
        while (size > 0)
        {
            if (stop) return false;
            const int ready = socket.waitUntilReady (false, 200);
            if (ready < 0) return false;
            if (ready == 0) continue;
           #if JUCE_WINDOWS
            const int sent = socket.write (data, (int) size);
           #else
            // (Not through the socket's own write: a server that closed the connection would end Maket with a signal.)
            int flags = 0;
           #if defined (MSG_NOSIGNAL)
            flags = MSG_NOSIGNAL;
           #endif
            const auto sent = ::send (socket.getRawSocketHandle(), data, size, flags);
            if (sent < 0 && (errno == EINTR || errno == EAGAIN)) continue;
           #endif
            if (sent <= 0) return false;
            data += sent;
            size -= (size_t) sent;
        }
        return true;
    }

    /** One request and its answer. `taken` is called each time something of the body came in. */
    End exchange (const Address& address, const juce::String& method, const juce::String& what, const juce::String& key, const juce::String& json,
                  const std::atomic<bool>& stop, double seconds, Incoming& in, juce::String& error, const std::function<void (Incoming&)>& taken = {})
    {
        const auto from = juce::Time::getMillisecondCounterHiRes();
        const auto isTimeUp = [&] { return juce::Time::getMillisecondCounterHiRes() - from > seconds * 1000.0; };
        juce::StreamingSocket socket;
        if (! socket.connect (address.host, address.port, 3000))
        {
            error = "No model server answers at " + address.shown() + ". Is it running (Ollama, LM Studio, oMLX), and is this the port it names?";
            return End::failed;
        }
       #if JUCE_MAC
        const int on = 1;
        ::setsockopt (socket.getRawSocketHandle(), SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof (on));
       #endif

        const auto bytes = json.toRawUTF8();
        const auto size = json.getNumBytesAsUTF8();
        juce::String head;
        head << method << " " << address.path << "/v1/" << what << " HTTP/1.1\r\n"
             << "Host: " << address.host << ":" << address.port << "\r\n"
             << "User-Agent: Maket\r\nAccept: application/json, text/event-stream\r\nConnection: close\r\n";
        if (key.isNotEmpty()) head << "Authorization: Bearer " << key.removeCharacters ("\r\n") << "\r\n";
        if (json.isNotEmpty()) head << "Content-Type: application/json\r\nContent-Length: " << (juce::int64) size << "\r\n";
        head << "\r\n";
        if (! sendAll (socket, head.toRawUTF8(), head.getNumBytesAsUTF8(), stop) || (size > 0 && ! sendAll (socket, bytes, size, stop)))
        {
            if (stop) return End::stopped;
            error = "The model server at " + address.shown() + " closed the connection.";
            return End::failed;
        }

        std::vector<char> buffer (16384);
        for (;;)
        {
            if (stop) return End::stopped;
            if (isTimeUp()) return End::timeUp;
            const int ready = socket.waitUntilReady (true, 100);
            if (ready == 0) continue;
            const int got = ready < 0 ? -1 : socket.read (buffer.data(), (int) buffer.size(), false);
            if (got > 0) in.add (buffer.data(), (size_t) got);
            if (in.headed && taken) taken (in);
            if (in.complete) return End::done;
            if (in.broken) { error = "What answers at " + address.shown() + " is no model server."; return End::failed; }
            if (got <= 0)
            {
                // (The end of the connection is the end of an answer that did not say how long it is.)
                if (in.headed && ! in.chunked && in.length < 0) return End::done;
                error = "The model server at " + address.shown() + " broke off its answer.";
                return End::failed;
            }
        }
    }

    /** What a server says is wrong, out of the forms they write it in. */
    juce::String faultIn (const std::string& body)
    {
        const auto text = juce::String::fromUTF8 (body.data(), (int) juce::jmin (body.size(), (size_t) 20000)).trim();
        const auto told = juce::JSON::parse (text);
        const auto error = told.getProperty ("error", told.getProperty ("detail", juce::var()));
        auto said = error.isString() ? error.toString() : error.getProperty ("message", juce::var()).toString();
        if (said.isEmpty()) said = text;
        said = said.replaceCharacters ("\r\n\t", "   ").trim();
        return said.length() > 300 ? said.substring (0, 300) + "..." : said;
    }

    juce::String wordsFor (int status, const std::string& body, const juce::String& model, const Address& address)
    {
        const auto said = faultIn (body);
        const juce::String tail = said.isNotEmpty() ? " It says: " + said : juce::String();
        if (status == 401 || status == 403) return "The model server at " + address.shown() + " asks for a key: give it under Utilities > Preferences, Script helper." + tail;
        if (status == 404) return "The model server at " + address.shown() + " does not know " + (model.isNotEmpty() ? "the model \"" + model + "\"" : juce::String ("this request")) + "." + tail;
        return "The model server at " + address.shown() + " refused the request (" + juce::String (status) + ")." + tail;
    }
}

juce::StringArray ServerModel::models (const std::atomic<bool>& stop, double seconds, juce::String& error) const
{
    juce::StringArray names;
    Incoming in;
    const auto end = exchange (address, "GET", "models", key, {}, stop, seconds, in, error);
    if (end == End::timeUp) error = "The model server at " + address.shown() + " did not answer in time.";
    if (end != End::done) return names;
    if (in.status != 200) { error = wordsFor (in.status, in.body, {}, address); return names; }
    const auto list = juce::JSON::parse (juce::String::fromUTF8 (in.body.data(), (int) in.body.size())).getProperty ("data", juce::var());
    if (list.isArray())
        for (const auto& one : *list.getArray())
            if (const auto id = one.getProperty ("id", juce::var()).toString(); id.isNotEmpty()) names.addIfNotAlreadyThere (id);
    if (names.isEmpty()) error = "The model server at " + address.shown() + " has no model yet: download one in it first.";
    return names;
}

Answer ServerModel::ask (const std::vector<Message>& talk, const std::atomic<bool>& stop, double seconds, const std::function<void (int, int)>& progress)
{
    const double from = juce::Time::getMillisecondCounterHiRes();
    const auto left = [&] { return seconds - (juce::Time::getMillisecondCounterHiRes() - from) / 1000.0; };
    Answer answer;
    if (name.isEmpty())
    {
        // (Models that only measure texts cannot hold a talk.)
        for (const auto& one : models (stop, juce::jmin (10.0, seconds), answer.error))
            if (name.isEmpty() && ! one.containsIgnoreCase ("embed") && ! one.containsIgnoreCase ("rerank")) name = one;
        if (stop) { answer.stopped = true; return answer; }
        if (name.isEmpty())
        {
            if (answer.error.isEmpty()) answer.error = "The model server at " + address.shown() + " has no model that can hold a talk.";
            return answer;
        }
    }

    for (;;)
    {
        auto* request = new juce::DynamicObject();
        const juce::var whole (request);
        request->setProperty ("model", name);
        juce::Array<juce::var> messages;
        for (const auto& one : talk)
        {
            auto* message = new juce::DynamicObject();
            message->setProperty ("role", one.role);
            message->setProperty ("content", one.content);
            messages.add (juce::var (message));
        }
        request->setProperty ("messages", messages);
        request->setProperty ("temperature", 0.2);
        request->setProperty ("max_tokens", longestAnswer);
        request->setProperty ("stream", true);
        auto* options = new juce::DynamicObject();
        options->setProperty ("include_usage", true);
        request->setProperty ("stream_options", juce::var (options));
        if (! plainRequest)
        {
            // A model that first thinks at length would take minutes for a short script. Ollama is told by the first of
            // these, llama.cpp and the servers that use a model's own template by the second.
            request->setProperty ("reasoning_effort", "none");
            auto* extra = new juce::DynamicObject();
            extra->setProperty ("enable_thinking", false);
            request->setProperty ("chat_template_kwargs", juce::var (extra));
        }

        Incoming in;
        size_t read = 0;            // how much of the body was read as events
        int thought = 0;
        juce::String text, told;    // `told`: an error in the middle of the events
        const auto takePiece = [&] (const juce::var& piece)
        {
            if (const auto error = piece.getProperty ("error", juce::var()); ! error.isVoid())
                told = error.isString() ? error.toString() : error.getProperty ("message", "an error it does not name").toString();
            if (const auto usage = piece.getProperty ("usage", juce::var()); usage.isObject())
                answer.readTokens = juce::jmax (answer.readTokens, (int) usage.getProperty ("prompt_tokens", 0));
            const auto choices = piece.getProperty ("choices", juce::var());
            if (! choices.isArray() || choices.size() == 0) return;
            const auto first = choices[0];
            const auto said = first.getProperty ("delta", first.getProperty ("message", juce::var()));
            if (const auto content = said.getProperty ("content", juce::var()); content.isString()) text << content.toString();
            for (const auto* thinking : { "reasoning_content", "reasoning" })
                if (const auto content = said.getProperty (thinking, juce::var()); content.isString()) { thought += content.toString().length(); break; }
            if (first.getProperty ("finish_reason", juce::var()).toString() == "length") answer.cut = true;
        };
        const auto takeEvents = [&] (Incoming& so)
        {
            if (so.status != 200 || ! so.events) return;
            for (auto end = so.body.find ('\n', read); end != std::string::npos; end = so.body.find ('\n', read))
            {
                const auto line = juce::String::fromUTF8 (so.body.data() + read, (int) (end - read)).trim();
                read = end + 1;
                if (! line.startsWith ("data:")) continue;
                const auto data = line.substring (5).trim();
                if (data == "[DONE]") { so.complete = true; break; }
                takePiece (juce::JSON::parse (data));
            }
            if (progress) progress (text.length(), thought);
        };

        juce::String error;
        const auto end = exchange (address, "POST", "chat/completions", key, juce::JSON::toString (whole, true), stop, juce::jmax (0.0, left()), in, error, takeEvents);
        if (end == End::stopped) { answer.stopped = true; return answer; }
        if (end == End::timeUp) { answer.timeUp = true; return answer; }
        if (end == End::failed) { answer.error = error; return answer; }
        if (in.status != 200)
        {
            // A server that does not know the fields that turn thinking off is asked once more without them.
            if (in.status >= 400 && in.status < 500 && in.status != 401 && in.status != 403 && in.status != 404 && ! plainRequest) { plainRequest = true; continue; }
            answer.error = wordsFor (in.status, in.body, name, address);
            return answer;
        }
        if (! in.events) takePiece (juce::JSON::parse (juce::String::fromUTF8 (in.body.data(), (int) in.body.size())));
        if (told.isNotEmpty()) { answer.error = "The model server at " + address.shown() + " says: " + told.substring (0, 300); return answer; }
        answer.text = text;
        answer.ok = text.trim().isNotEmpty();
        if (! answer.ok)
            answer.error = thought > 0 ? "\"" + name + "\" spent its whole answer on thinking and wrote no script. Turn thinking off for it in the model server, or choose another model."
                                       : "\"" + name + "\" gave an empty answer.";
        return answer;
    }
}

} // namespace maket::helper
