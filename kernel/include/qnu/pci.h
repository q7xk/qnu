// kernel/include/qnu/pci.h: defines pci_init, pci_dump, pci_wireless_dump.
#ifndef QNU_PCI_H
#define QNU_PCI_H
#include <qnu/types.h>
void pci_init(void);
void pci_dump(void);
void pci_wireless_dump(void);
void pci_usb_dump(void);
void pci_storage_dump(void);
u32 pci_read32(u8 bus,u8 dev,u8 func,u8 off);
void pci_write32(u8 bus,u8 dev,u8 func,u8 off,u32 val);
int pci_dev_count(void);
bool pci_has_ethernet(void);
bool pci_has_wifi(void);
bool pci_has_bluetooth(void);
#endif
