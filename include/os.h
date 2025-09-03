// include/os.h
#ifndef OS_H
#define OS_H

void* os_alloc(size_t size);
void os_free(void* ptr, size_t size);

#endif // OS_H
