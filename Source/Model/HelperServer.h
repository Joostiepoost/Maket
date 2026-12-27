// HelperServer.h — stage 18a: the way to a model server.
//
// Maket holds no language model. It talks to a program that does (Ollama,
// LM Studio, oMLX, llama.cpp's server), which answers at an address on this
// Mac or in the home network, in the request form they all share ("OpenAI
// compatible": POST /v1/chat/completions, GET /v1/models).
//
// What goes to that address goes nowhere else: an address outside this Mac
// and the home network is refused, and an answer that points to another
// address is not followed.
//
// The request is written over a plain socket, so that Stop breaks it off at
// once: a server that sees the connection close ends its work too.
//
// No interface code.

#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <functional>
#include <vector>

namespace maket::helper
{

/** Where the model server listens. */
struct Address
{
    juce::String host;
    int port = 0;
    juce::String path;          // what stands before "/v1" ("" mostly)

    bool isSet() const          { return host.isNotEmpty() && port > 0; }
    juce::String shown() const  { return host + ":" + juce::String (port) + path; }
};

/** Reads an address as it is typed: "127.0.0.1:11434", "http://localhost:1234/v1", "studio.local:8080". Fails, in
    words, for what is no address, and for one outside this Mac and the home network. */
juce::Result readAddress (const juce::String& typed, Address& address);

/** One turn of the talk: who says it ("system", "user" or "assistant") and what. */
struct Message
{
    juce::String role, content;
};

struct Answer
{
    bool ok = false;
    bool stopped = false;       // by Stop
    bool timeUp = false;
    bool cut = false;           // the answer reached its greatest length before it was done
    juce::String text;
    juce::String error;         // in words
    int readTokens = 0;         // how long the server says the request was (0: it did not say)
};

/** Something that answers a talk: a model server, or a stand-in in the checks. */
class Model
{
public:
    virtual ~Model() = default;
    /** `progress` hears how many signs of the answer (and of the model's own thinking) have come in; it is called on
        the thread `ask` is on. */
    virtual Answer ask (const std::vector<Message>&, const std::atomic<bool>& stop, double seconds,
                        const std::function<void (int answered, int thought)>& progress) = 0;
};

class ServerModel : public Model
{
public:
    ServerModel (Address where, juce::String modelName, juce::String keyToUse = {})
        : address (std::move (where)), name (std::move (modelName)), key (std::move (keyToUse)) {}

    Answer ask (const std::vector<Message>&, const std::atomic<bool>& stop, double seconds,
                const std::function<void (int, int)>& progress) override;

    /** The names of the models the server has. */
    juce::StringArray models (const std::atomic<bool>& stop, double seconds, juce::String& error) const;

    /** With no name given, the first of the server's models that can hold a talk is taken; this names it. */
    juce::String modelName() const      { return name; }

    /** The longest answer asked for, in tokens. */
    static constexpr int longestAnswer = 3000;

private:
    Address address;
    juce::String name, key;
    bool plainRequest = false;      // the server refused the two fields that turn thinking off: they are left out
};

} // namespace maket::helper
