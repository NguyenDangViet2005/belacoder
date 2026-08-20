#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <arpa/inet.h>
#include <time.h>
#include <srt.h>

static int running = 1;
static SRTSOCKET server_sock = SRT_INVALID_SOCK;
static SRTSOCKET client_sock = SRT_INVALID_SOCK;

void sig_handler(int sig) {
    running = 0;
    if (client_sock != SRT_INVALID_SOCK) srt_close(client_sock);
    if (server_sock != SRT_INVALID_SOCK) srt_close(server_sock);
}

void print_qos_stats(SRT_TRACEBSTATS *stats, int latency_configured) {
    double loss_rate = 0.0;
    int total_pkts = stats->pktRecvTotal + stats->pktRcvLossTotal;
    if (total_pkts > 0) {
        loss_rate = (double)stats->pktRcvLossTotal / total_pkts * 100.0;
    }

    // Formula to calculate recommended SRT Latency:
    // Loss <= 1%:  Multiplier = 3x RTT
    // Loss 1-5%:   Multiplier = 4x RTT
    // Loss 5-10%:  Multiplier = 5x RTT
    // Loss > 10%:  Multiplier = 6x - 8x RTT
    double multiplier = 3.0;
    if (loss_rate > 10.0) multiplier = 6.0;
    else if (loss_rate > 5.0) multiplier = 5.0;
    else if (loss_rate > 1.0) multiplier = 4.0;

    int rtt = (int)stats->msRTT;
    int recommended_latency = (int)(rtt * multiplier);
    if (recommended_latency < 100) recommended_latency = 100;

    fprintf(stderr, "\n==================== [ SRT QoS MONITOR ] ====================\n");
    fprintf(stderr, " [Network Link]\n");
    fprintf(stderr, "   * RTT (Round Trip Time)   : %d ms (RTT Variance: %d ms)\n", rtt, (int)stats->msRTT / 2);
    fprintf(stderr, "   * Estimated Bandwidth     : %.2f Mbps\n", stats->mbpsBandwidth);
    fprintf(stderr, "   * Current Receive Rate    : %.2f Mbps\n", stats->mbpsRecvRate);
    fprintf(stderr, " [Transmission Quality]\n");
    fprintf(stderr, "   * Total Packets Received  : %lld\n", (long long)stats->pktRecvTotal);
    fprintf(stderr, "   * Packet Loss Rate        : %.2f %% (Lost pkts: %d)\n", loss_rate, stats->pktRcvLossTotal);
    fprintf(stderr, "   * Dropped (Too Late pkts) : %d\n", stats->pktRcvDropTotal);
    fprintf(stderr, "   * Belated pkts received   : %lld\n", (long long)stats->pktRcvBelated);
    fprintf(stderr, " [Latency & Buffer Health]\n");
    fprintf(stderr, "   * Configured SRT Latency  : %d ms\n", latency_configured);
    fprintf(stderr, "   * Current Receiver Buffer : %d ms (%d packets)\n", stats->msRcvBuf, stats->pktRcvBuf);
    fprintf(stderr, "   >>> GỢI Ý LATENCY TỐI ƯU   : %d ms (Công thức: %.1fx RTT @ Loss %.1f%%)\n", 
            recommended_latency, multiplier, loss_rate);
    
    if (stats->pktRcvDropTotal > 0) {
        fprintf(stderr, "   ⚠️ CẢNH BÁO: Đang có %d gói bị DROP do vượt quá latency! Nên tăng -l lên >= %d ms\n",
                stats->pktRcvDropTotal, recommended_latency);
    } else {
        fprintf(stderr, "   ✅ TRẠNG THÁI: Rất tốt (Không có gói bị drop trễ, hình ảnh mượt mà)\n");
    }
    fprintf(stderr, "============================================================\n");
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <PORT> [LATENCY_MS]\n", argv[0]);
        fprintf(stderr, "Example: %s 5000 500 | ffplay -i - -fflags nobuffer\n", argv[0]);
        return 1;
    }

    int port = atoi(argv[1]);
    int latency = (argc >= 3) ? atoi(argv[2]) : 500;

    signal(SIGINT, sig_handler);
    signal(SIGTERM, sig_handler);

    srt_startup();

    server_sock = srt_create_socket();
    if (server_sock == SRT_INVALID_SOCK) {
        fprintf(stderr, "Failed to create SRT socket\n");
        return 1;
    }

    srt_setsockflag(server_sock, SRTO_LATENCY, &latency, sizeof(latency));

    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons(port);
    sa.sin_addr.s_addr = INADDR_ANY;

    if (srt_bind(server_sock, (struct sockaddr*)&sa, sizeof(sa)) == SRT_ERROR) {
        fprintf(stderr, "Failed to bind to port %d: %s\n", port, srt_getlasterror_str());
        return 1;
    }

    if (srt_listen(server_sock, 1) == SRT_ERROR) {
        fprintf(stderr, "Failed to listen: %s\n", srt_getlasterror_str());
        return 1;
    }

    fprintf(stderr, "[SRT Receiver] Listening on port %d with latency=%d ms...\n", port, latency);
    fprintf(stderr, "[SRT Receiver] Waiting for Belacoder to connect...\n");

    struct sockaddr_in client_sa;
    int client_sa_len = sizeof(client_sa);
    client_sock = srt_accept(server_sock, (struct sockaddr*)&client_sa, &client_sa_len);
    if (client_sock == SRT_INVALID_SOCK) {
        fprintf(stderr, "Accept failed\n");
        return 1;
    }

    fprintf(stderr, "[SRT Receiver] Connected from %s:%d!\n", 
            inet_ntoa(client_sa.sin_addr), ntohs(client_sa.sin_port));

    char buf[1316 * 10];
    uint64_t last_stat_time = 0;
    struct timespec ts;

    while (running) {
        int n = srt_recv(client_sock, buf, sizeof(buf));
        if (n <= 0) {
            fprintf(stderr, "[SRT Receiver] Stream ended or connection lost.\n");
            break;
        }

        // Pipe TS data to stdout
        if (write(STDOUT_FILENO, buf, n) < 0) {
            // Broken pipe
            break;
        }

        clock_gettime(CLOCK_MONOTONIC, &ts);
        uint64_t now = ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
        if (now - last_stat_time >= 1000) {
            SRT_TRACEBSTATS stats;
            if (srt_bstats(client_sock, &stats, 1) == 0) {
                print_qos_stats(&stats, latency);
            }
            last_stat_time = now;
        }
    }

    srt_close(client_sock);
    srt_close(server_sock);
    srt_cleanup();
    return 0;
}
