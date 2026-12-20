typedef void
dht_callback(void *closure, int32_t event,
             const uint8_t *info_hash,
             const void *data, size_t data_len);

#define DHT_EVENT_NONE 0
#define DHT_EVENT_VALUES 1
#define DHT_EVENT_VALUES6 2
#define DHT_EVENT_SEARCH_DONE 3
#define DHT_EVENT_SEARCH_DONE6 4
#define DHT_EVENT_ADDED 5           // Node was added
#define DHT_EVENT_SENT 6            // We sent request to node
#define DHT_EVENT_REPLY 7           // Node sent us a reply
#define DHT_EVENT_REMOVED 8         // Node was removed from DHT table

extern FILE *dht_debug;

int32_t dht_init(int32_t s, int32_t s6, const uint8_t *id, const uint8_t *v);
int32_t dht_insert_node(const uint8_t *id, struct sockaddr *sa, int32_t salen);
int32_t dht_ping_node(struct sockaddr *sa, int32_t salen);
int32_t dht_periodic(const uint8_t *buf, size_t buflen,
                 const struct sockaddr *from, int32_t fromlen,
                 time_t *tosleep, dht_callback *callback, void *closure);
int32_t dht_search(const uint8_t *id, int32_t port, bool seed, bool noseed, int32_t af,
               dht_callback *callback, void *closure);
int32_t dht_nodes(int32_t af,
              int32_t *good_return, int32_t *dubious_return, int32_t *cached_return,
              int32_t *incoming_return);
//void dht_dump_tables(FILE *f);
int32_t dht_get_nodes(struct sockaddr_in *sin, uint8_t* id, int32_t *num,
                  struct sockaddr_in6 *sin6, uint8_t* id6, int32_t *num6);
int32_t dht_uninit(void);

/* This must be provided by the user. */
int32_t dht_blacklisted(const struct sockaddr *sa, int32_t salen);
void dht_hash(void *hash_return, int32_t hash_size,
              const void *v1, int32_t len1,
              const void *v2, int32_t len2,
              const void *v3, int32_t len3);
int32_t dht_random_bytes(void *buf, size_t size);
int32_t dht_sendto(int32_t s, const void *buf, int32_t len, int32_t flags,
               const struct sockaddr *to, int32_t tolen);
