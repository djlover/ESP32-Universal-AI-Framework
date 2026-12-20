#include <assert.h>
#include "../loader/main/ota_policy.h"
int main(void) {
 assert(ota_policy_allows(1,2,"demo","demo","esp32c6-4mb","esp32c6-4mb","dev","dev"));
 assert(!ota_policy_allows(2,2,"demo","demo","c6","c6","dev","dev"));
 assert(!ota_policy_allows(3,2,"demo","demo","c6","c6","dev","dev"));
 assert(!ota_policy_allows(1,2,"other","demo","c6","c6","dev","dev"));
 assert(!ota_policy_allows(1,2,"demo","demo","s3","c6","dev","dev"));
 assert(!ota_policy_allows(1,2,"demo","demo","c6","c6","stable","dev"));
 assert(!ota_policy_allows(1,2,0,"demo","c6","c6","dev","dev"));
 assert(!ota_policy_allows(1,UINT32_MAX,"demo","demo","c6","c6","dev","dev"));
 return 0;
}
