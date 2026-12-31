#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <netdb.h>
#include <netinet/in.h>

#include <nds.h>
#include <dswifi9.h>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/ssl.h>

#include "ca_bundle.h"
#include "config.h"
#include "net.h"

#define WIFI_FRAMES (60 * 20)
#define IO_FRAMES (60 * 15)

volatile unsigned frameCount;

static mbedtls_ssl_context ssl;
static mbedtls_ssl_config config;
static mbedtls_x509_crt authorities;
static mbedtls_ctr_drbg_context rng;
static mbedtls_entropy_context entropy;
static bool wifiInitialized, tlsReady, connected;
static int sock = -1;
static char connectedHost[128];
static unsigned char input[16384];
static size_t inputStart, inputEnd;
static NetTick currentTick;
static NetError failure;
static int lastStatus;

static bool waitStep(unsigned since, unsigned limit)
{
    if (currentTick && !currentTick())
        failure = NET_CANCELLED;
    else if (frameCount - since > limit)
        failure = NET_TIMEOUT;
    else
    {
        swiWaitForVBlank();
        return true;
    }
    return false;
}

static int bioSend(void *context, const unsigned char *data, size_t length)
{
    int sent = send(sock, data, length, 0);
    if (sent >= 0)
        return sent;
    return errno == EWOULDBLOCK || errno == EAGAIN ? MBEDTLS_ERR_SSL_WANT_WRITE : MBEDTLS_ERR_NET_SEND_FAILED;
}

static int bioReceive(void *context, unsigned char *data, size_t length)
{
    int received = recv(sock, data, length, 0);
    if (received >= 0)
        return received;
    return errno == EWOULDBLOCK || errno == EAGAIN ? MBEDTLS_ERR_SSL_WANT_READ : MBEDTLS_ERR_NET_RECV_FAILED;
}

void netClose(void)
{
    if (connected)
        mbedtls_ssl_close_notify(&ssl);
    connected = false;
    if (sock >= 0)
        closesocket(sock);
    sock = -1;
    inputStart = inputEnd = 0;
}

NetError netStart(NetTick tick)
{
    currentTick = tick;
    failure = NET_OK;
    if (!wifiInitialized)
        wifiInitialized = Wifi_InitDefault(INIT_ONLY);
    if (!wifiInitialized)
        return NET_NO_WIFI;
    if (Wifi_AssocStatus() != ASSOCSTATUS_ASSOCIATED)
    {
        netClose();
        Wifi_AutoConnect();
        unsigned since = frameCount;
        int status;
        while ((status = Wifi_AssocStatus()) != ASSOCSTATUS_ASSOCIATED)
            if (status == ASSOCSTATUS_CANNOTCONNECT || !waitStep(since, WIFI_FRAMES))
                return failure == NET_CANCELLED ? NET_CANCELLED : NET_NO_WIFI;
    }
    if (tlsReady)
        return NET_OK;
    mbedtls_ssl_init(&ssl);
    mbedtls_ssl_config_init(&config);
    mbedtls_x509_crt_init(&authorities);
    mbedtls_ctr_drbg_init(&rng);
    mbedtls_entropy_init(&entropy);
    if (mbedtls_ctr_drbg_seed(&rng, mbedtls_entropy_func, &entropy, NULL, 0) != 0)
        return NET_TLS;
    if (mbedtls_x509_crt_parse_file(&authorities, STORE_DIR "/certs/cacert.pem") < 0)
    {
        mbedtls_x509_crt_free(&authorities);
        mbedtls_x509_crt_init(&authorities);
        if (mbedtls_x509_crt_parse(&authorities, (const unsigned char *)caBundle, sizeof(caBundle)) < 0)
            return NET_CERT;
    }
    if (mbedtls_ssl_config_defaults(&config, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT) != 0)
        return NET_TLS;
    mbedtls_ssl_conf_authmode(&config, MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_ca_chain(&config, &authorities, NULL);
    mbedtls_ssl_conf_rng(&config, mbedtls_ctr_drbg_random, &rng);
    if (mbedtls_ssl_setup(&ssl, &config) != 0)
        return NET_TLS;
    tlsReady = true;
    return NET_OK;
}

static NetError openConnection(const char *host)
{
    netClose();
    struct hostent *entry = gethostbyname(host);
    if (!entry || !entry->h_addr_list[0])
        return NET_DNS;
    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
        return NET_CONNECT;
    struct sockaddr_in address = { .sin_family = AF_INET, .sin_port = htons(443) };
    memcpy(&address.sin_addr, entry->h_addr_list[0], sizeof(address.sin_addr));
    if (connect(sock, (struct sockaddr *)&address, sizeof(address)) != 0)
        return NET_CONNECT;
    int enabled = 1;
    ioctl(sock, FIONBIO, &enabled);
    unsigned since;
    int result;
    if (mbedtls_ssl_session_reset(&ssl) != 0 || mbedtls_ssl_set_hostname(&ssl, host) != 0)
        return NET_TLS;
    mbedtls_ssl_set_bio(&ssl, NULL, bioSend, bioReceive, NULL);
    since = frameCount;
    while ((result = mbedtls_ssl_handshake(&ssl)) != 0)
    {
        if (result != MBEDTLS_ERR_SSL_WANT_READ && result != MBEDTLS_ERR_SSL_WANT_WRITE)
        {
            if (result != MBEDTLS_ERR_X509_CERT_VERIFY_FAILED)
                return NET_TLS;
            uint32_t flags = mbedtls_ssl_get_verify_result(&ssl);
            return flags & (MBEDTLS_X509_BADCERT_EXPIRED | MBEDTLS_X509_BADCERT_FUTURE) ? NET_CLOCK : NET_CERT;
        }
        if (!waitStep(since, IO_FRAMES))
            return failure;
    }
    connected = true;
    snprintf(connectedHost, sizeof(connectedHost), "%s", host);
    return NET_OK;
}

static bool fill(void)
{
    unsigned since = frameCount;
    if (currentTick && !currentTick())
    {
        failure = NET_CANCELLED;
        return false;
    }
    while (1)
    {
        int result = mbedtls_ssl_read(&ssl, input, sizeof(input));
        if (result > 0)
        {
            inputStart = 0;
            inputEnd = result;
            return true;
        }
        if (result != MBEDTLS_ERR_SSL_WANT_READ && result != MBEDTLS_ERR_SSL_WANT_WRITE)
        {
            failure = NET_CONNECT;
            return false;
        }
        if (!waitStep(since, IO_FRAMES))
            return false;
    }
}

static bool readLine(char *line, size_t size)
{
    size_t length = 0;
    while (1)
    {
        if (inputStart == inputEnd && !fill())
            return false;
        char next = input[inputStart++];
        if (next == '\n')
            break;
        if (next != '\r' && length + 1 < size)
            line[length++] = next;
    }
    line[length] = '\0';
    return true;
}

static bool readBody(size_t length, NetSink sink, void *context)
{
    while (length)
    {
        if (inputStart == inputEnd && !fill())
            return false;
        size_t part = inputEnd - inputStart;
        if (part > length)
            part = length;
        if (!sink(input + inputStart, part, context))
        {
            failure = NET_WRITE;
            return false;
        }
        inputStart += part;
        length -= part;
    }
    return true;
}

static bool sendRequest(const char *host, const char *path, size_t offset)
{
    static char request[2560];
    char range[48] = "";
    if (offset)
        snprintf(range, sizeof(range), "Range: bytes=%lu-\r\n", (unsigned long)offset);
    int length = snprintf(request, sizeof(request),
        "GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: GNShop/1.0 (Nintendo DSi)\r\nAccept-Encoding: identity\r\nConnection: keep-alive\r\n%s\r\n", path, host, range);
    if (length >= (int)sizeof(request))
        return false;
    unsigned since = frameCount;
    for (int sent = 0; sent < length;)
    {
        int result = mbedtls_ssl_write(&ssl, (const unsigned char *)request + sent, length - sent);
        if (result > 0)
            sent += result;
        else if ((result != MBEDTLS_ERR_SSL_WANT_READ && result != MBEDTLS_ERR_SSL_WANT_WRITE) || !waitStep(since, IO_FRAMES))
            return false;
    }
    return true;
}

static NetError request(char *url, size_t urlSize, size_t offset, NetSink sink, NetResponse response, void *context, bool *redirected)
{
    static char line[2048], location[2048];
    char host[128];
    location[0] = '\0';
    if (strncmp(url, "https://", 8))
        return NET_HTTP;
    const char *slash = strchr(url + 8, '/');
    if (!slash || slash - url - 8 >= (int)sizeof(host))
        return NET_HTTP;
    snprintf(host, sizeof(host), "%.*s", (int)(slash - url - 8), url + 8);
    bool reused = connected && !strcmp(host, connectedHost);
    while (1)
    {
        failure = NET_OK;
        if (!reused)
        {
            NetError error = openConnection(host);
            if (error != NET_OK)
                return error;
        }
        if (sendRequest(host, slash, offset) && readLine(line, sizeof(line)))
            break;
        if (!reused || failure == NET_CANCELLED)
            return failure ? failure : NET_CONNECT;
        reused = false;
    }
    int status = 0;
    long length = -1, rangeStart = -1;
    bool chunked = false, closing = false;
    sscanf(line, "HTTP/%*s %d", &status);
    while (readLine(line, sizeof(line)) && line[0])
    {
        if (!strncasecmp(line, "Content-Length:", 15))
            length = strtol(line + 15, NULL, 10);
        else if (!strncasecmp(line, "Content-Range:", 14))
            sscanf(line + 14, " bytes %ld-", &rangeStart);
        else if (!strncasecmp(line, "Transfer-Encoding:", 18) && strstr(line, "chunked"))
            chunked = true;
        else if (!strncasecmp(line, "Connection:", 11) && strstr(line, "close"))
            closing = true;
        else if (!strncasecmp(line, "Location:", 9))
            snprintf(location, sizeof(location), "%s", line + 9 + strspn(line + 9, " "));
    }
    if (failure)
        return failure;
    lastStatus = status;
    if (status == 301 || status == 302 || status == 307 || status == 308)
    {
        netClose();
        if (location[0] == '/')
            snprintf(url, urlSize, "https://%s%s", host, location);
        else
            snprintf(url, urlSize, "%s", location);
        *redirected = true;
        return NET_OK;
    }
    bool partial = status == 206 && offset && rangeStart == (long)offset;
    if (status != 200 && !partial)
        return NET_HTTP;
    if (response && !response(status, context))
        return NET_WRITE;
    if (chunked)
    {
        while (1)
        {
            if (!readLine(line, sizeof(line)))
                return failure;
            size_t size = strtoul(line, NULL, 16);
            if (!size)
                break;
            if (!readBody(size, sink, context) || !readLine(line, sizeof(line)))
                return failure;
        }
        while (readLine(line, sizeof(line)) && line[0])
            ;
    }
    else if (length < 0)
        return NET_HTTP;
    else if (!readBody(length, sink, context))
        return failure;
    if (closing)
        netClose();
    return failure;
}

NetError netGetFrom(const char *url, size_t offset, NetSink sink, NetResponse response, void *context, NetTick tick)
{
    static char target[2048];
    snprintf(target, sizeof(target), "%s", url);
    currentTick = tick;
    lastStatus = 0;
    for (int hop = 0; hop < 5; hop++)
    {
        bool redirected = false;
        NetError error = request(target, sizeof(target), offset, sink, response, context, &redirected);
        if (error != NET_OK)
        {
            netClose();
            return error;
        }
        if (!redirected)
            return NET_OK;
    }
    return NET_HTTP;
}

NetError netGet(const char *url, NetSink sink, void *context, NetTick tick)
{
    return netGetFrom(url, 0, sink, NULL, context, tick);
}

int netStatus(void)
{
    return lastStatus;
}

bool netWait(unsigned frames, NetTick tick)
{
    unsigned since = frameCount;
    while (frameCount - since < frames)
    {
        if (tick && !tick())
            return false;
        swiWaitForVBlank();
    }
    return true;
}

bool netOnline(void)
{
    return wifiInitialized && Wifi_AssocStatus() == ASSOCSTATUS_ASSOCIATED;
}

void netShutdown(void)
{
    netClose();
    if (netOnline())
        Wifi_DisconnectAP();
}
