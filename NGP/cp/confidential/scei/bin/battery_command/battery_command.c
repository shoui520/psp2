/*
 * battery_command: the registers of the battery gauge the CP plays on its I2C slave port
 * (the kernel's i2c-mp200 driver, /proc/sce_i2c_slave_w and /proc/sce_i2c_slave_r).
 *
 *   battery_command w   load the register table
 *   battery_command     print the registers the master wrote
 */

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>

enum {
  command_size_max = 4,
  buffer_size      = 224
};

/* as i2c_slave_write_handler() reads them: a command (with a sub command when its size is 3)
   and the value it reads, high byte first; no value for a register the master writes */
struct register_command_t {
  int         command_size;
  char        command[command_size_max];
  int         value_size;
  const char *value;
};

static struct register_command_t register_commands[] = {
  { 1, "\xa0",         2, "\x80\x32" },
  { 1, "\xa1",         2, "\x83\x20" },
  { 1, "\xa2",         2, "\x00\x00" },
  { 3, "\x00\x03\x00", 2, "\x00\x00" },
  { 3, "\x00\x02\x00", 2, "\x00\x00" },
  { 3, "\x00\x01\x00", 2, "\x20\x05" },
  { 1, "\x06",         2, "\xb3\x0b" },
  { 1, "\x08",         2, "\x49\x10" },
  { 1, "\x10",         2, "\x8b\x08" },
  { 1, "\x12",         2, "\x8b\x08" },
  { 1, "\x14",         2, "\x00\x00" },
  { 1, "\x16",         2, "\xff\xff" },
  { 1, "\x20",         2, "\xaf\x0b" },
  { 1, "\x28",         2, "\x64\x03" },
  { 1, "\x2c",         2, "\x64\x00" },
  { 1, "\xa3",         0, NULL },
  { 1, "\xa4",         0, NULL },
  { 1, "\xa5",         0, NULL },
  { 1, "\xa6",         0, NULL },
  { 1, "\xa7",         0, NULL },
  { 1, "\xa8",         0, NULL },
  { 1, "\xb1",         0, NULL },
  { 0 }
};

int i2c_slave_read(void)
{
  unsigned char buffer[buffer_size + 1];
  unsigned char* p;
  unsigned char* bottom;
  unsigned int read_size;
  int fd;

  fd = open("/proc/sce_i2c_slave_r", O_RDWR);
  if (fd < 0) {
    return -1;
  }
  read_size = read(fd, buffer, buffer_size);
  close(fd);

  printf("read_size = %d\n", read_size);
  if (read_size <= sizeof(unsigned int)) {
    return -1;
  }
  printf("byte_count = %d\n", *(unsigned int*)buffer);

  bottom = buffer + read_size - 3;
  for (p = buffer + sizeof(unsigned int); p < bottom; p += 3) {
    printf("%02x: %04x\n", p[0], (p[1] << 8) | p[2]);
  }
  return 0;
}

int i2c_slave_write(struct register_command_t *a_commands)
{
  unsigned char buffer[buffer_size + 1];
  int fd;
  int size = 0;

  fd = open("/proc/sce_i2c_slave_w", O_RDWR);
  if (fd < 0) {
    return -1;
  }

  for (; a_commands->command_size != 0; ++a_commands) {
    buffer[size++] = a_commands->command_size;
    memcpy(&buffer[size], a_commands->command, a_commands->command_size);
    size += a_commands->command_size;
    if (size >= buffer_size) {
      return -1;
    }
    buffer[size++] = a_commands->value_size;
    memcpy(&buffer[size], a_commands->value, a_commands->value_size);
    size += a_commands->value_size;
    if (size >= buffer_size) {
      return -1;
    }
  }
  buffer[size] = 0;

  write(fd, buffer, size);
  close(fd);
  return 0;
}

int main(int argc, char *argv[])
{
  if ((argc > 1) && (argv[1][0] == 'w')) {
    i2c_slave_write(register_commands);
  } else {
    i2c_slave_read();
  }
  return 0;
}
