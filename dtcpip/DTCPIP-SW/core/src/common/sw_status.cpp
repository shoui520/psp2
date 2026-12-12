/*
 * DTCPIP-SW status code mapping, move message helpers, and global constants.
 */

#include "../osal/sw_osal_cpp.h"

#include <string.h>

extern "C" {

extern const unsigned char g_swMwCertificateTemplate[4] = { 0, 0, 0, 0 };

int SwMwStatus(int status)
{
	switch (status) {
	case 0:
		return 0;
	case 1:
		return 1;
	case 2:
		return 2;
	case 3:
		return 3;
	case 4:
		return 4;
	case 5:
		return 5;
	case 6:
		return 6;
	case 7:
		return 7;
	case 8:
		return 8;
	case 9:
		return 9;
	case 10:
		return 10;
	case 11:
		return 11;
	case 12:
		return 12;
	case 13:
		return 13;
	case 100:
		return 100;
	case 101:
		return 101;
	case 102:
		return 102;
	case 103:
		return 103;
	case 200:
		return 200;
	case 201:
		return 201;
	case 202:
		return 202;
	case 203:
		return 203;
	case 204:
		return 204;
	case 205:
		return 205;
	case 206:
		return 206;
	case 207:
		return 207;
	case 208:
		return 208;
	case 209:
		return 209;
	case 210:
		return 210;
	case 211:
		return 211;
	case 212:
		return 212;
	case 213:
		return 213;
	case 214:
		return 214;
	case 215:
		return 215;
	case 1000:
		return 1000;
	case 1001:
		return 1001;
	case 1002:
		return 1002;
	case 1003:
		return 1003;
	case 1004:
		return 1004;
	case 1005:
		return 1005;
	case 1006:
		return 1006;
	case 1007:
		return 1007;
	case 1008:
		return 1008;
	case 1009:
		return 1009;
	case 1010:
		return 1010;
	case 1011:
		return 1011;
	case 1012:
		return 1012;
	case 1013:
		return 1013;
	case 1014:
		return 1014;
	case 1015:
		return 1015;
	case 1016:
		return 1016;
	case 1017:
		return 1017;
	case 1018:
		return 1018;
	case 1019:
		return 1019;
	case 1020:
		return 1020;
	case 1021:
		return 1021;
	case 1022:
		return 1022;
	case 1023:
		return 1023;
	case 1024:
		return 1024;
	case 1025:
		return 1025;
	case 1026:
		return 1026;
	case 1027:
		return 1027;
	case 1028:
		return 1028;
	case 1029:
		return 1029;
	case 1030:
		return 1030;
	case 1031:
		return 1031;
	case 1032:
		return 1032;
	case 1033:
		return 1033;
	case 1034:
		return 1034;
	case 1035:
		return 1035;
	case 1036:
		return 1036;
	case 1037:
		return 1037;
	case 1038:
		return 1038;
	case 1039:
		return 1039;
	case 1040:
		return 1040;
	case 1041:
		return 1041;
	case 1042:
		return 1042;
	case 1043:
		return 1043;
	case 1044:
		return 1044;
	case 1045:
		return 1045;
	case 1046:
		return 1046;
	case 1047:
		return 1047;
	case 1048:
		return 1048;
	case 1500:
		return 1500;
	case 1501:
		return 1501;
	case 1502:
		return 1502;
	case 1503:
		return 1503;
	case 1504:
		return 1504;
	case 1505:
		return 1505;
	case 1506:
		return 1506;
	case 1507:
		return 1507;
	case 1508:
		return 1508;
	case 1509:
		return 1509;
	case 1510:
		return 1510;
	case 1511:
		return 1511;
	case 1512:
		return 1512;
	case 1513:
		return 1513;
	case 1514:
		return 1514;
	case 1515:
		return 1515;
	case 1516:
		return 1516;
	case 1517:
		return 1517;
	case 1518:
		return 1518;
	case 1519:
		return 1519;
	case 1520:
		return 1520;
	case 1521:
		return 1521;
	case 1522:
		return 1522;
	case 1523:
		return 1523;
	case 1524:
		return 1524;
	case 1525:
		return 1525;
	case 1526:
		return 1526;
	case 1527:
		return 1527;
	case 1528:
		return 1528;
	case 1529:
		return 1529;
	case 1530:
		return 1530;
	case 1531:
		return 1531;
	case 1532:
		return 1532;
	case 1533:
		return 1533;
	case 1534:
		return 1534;
	case 1535:
		return 1535;
	case 1536:
		return 1536;
	case 1537:
		return 1537;
	case 1538:
		return 1538;
	case 1539:
		return 1539;
	case 1540:
		return 1540;
	case 1541:
		return 1541;
	case 1542:
		return 1542;
	case 1543:
		return 1543;
	case 1544:
		return 1544;
	case 1545:
		return 1545;
	case 1546:
		return 1546;
	case 1547:
		return 1547;
	case 1548:
		return 1548;
	case 1549:
		return 1549;
	case 1550:
		return 1550;
	case 1551:
		return 1551;
	case 1552:
		return 1552;
	case 1553:
		return 1553;
	case 1554:
		return 1554;
	case 1555:
		return 1555;
	case 1556:
		return 1556;
	case 1557:
		return 1557;
	case 1558:
		return 1558;
	case 1559:
		return 1559;
	case 1560:
		return 1560;
	case 1600:
		return 1600;
	case 1601:
		return 1601;
	case 1602:
		return 1602;
	case 1603:
		return 1603;
	case 1604:
		return 1604;
	case 1605:
		return 1605;
	case 1606:
		return 1606;
	case 1607:
		return 1607;
	case 1608:
		return 1608;
	case 1609:
		return 1609;
	case 1610:
		return 1610;
	case 1611:
		return 1611;
	case 1612:
		return 1612;
	case 1613:
		return 1613;
	case 1614:
		return 1614;
	case 1615:
		return 1615;
	case 1616:
		return 1616;
	case 1617:
		return 1617;
	case 1618:
		return 1618;
	case 1619:
		return 1619;
	case 1620:
		return 1620;
	case 1621:
		return 1621;
	case 1622:
		return 1622;
	case 1623:
		return 1623;
	case 1624:
		return 1624;
	case 1625:
		return 1625;
	case 1626:
		return 1626;
	case 1627:
		return 1627;
	case 1628:
		return 1628;
	case 1629:
		return 1629;
	case 1630:
		return 1630;
	case 1631:
		return 1631;
	case 1632:
		return 1632;
	case 1633:
		return 1633;
	case 1634:
		return 1634;
	case 1635:
		return 1635;
	case 1636:
		return 1636;
	case 1637:
		return 1637;
	case 1638:
		return 1638;
	case 1639:
		return 1639;
	case 1640:
		return 1640;
	case 1641:
		return 1641;
	case 1642:
		return 1642;
	case 1643:
		return 1643;
	case 1644:
		return 1644;
	case 1645:
		return 1645;
	case 1646:
		return 1646;
	case 1647:
		return 1647;
	case 1648:
		return 1648;
	case 1649:
		return 1649;
	case 1650:
		return 1650;
	case 1651:
		return 1651;
	case 1652:
		return 1652;
	case 10000:
		return 10000;
	case 10001:
		return 10001;
	case 10002:
		return 10002;
	case 10003:
		return 10003;
	case 10004:
		return 10004;
	case 10005:
		return 10005;
	case 10006:
		return 10006;
	case 10007:
		return 10007;
	case 10008:
		return 10008;
	case 10009:
		return 10009;
	case 10010:
		return 10010;
	case 10011:
		return 10011;
	case 10012:
		return 10012;
	case 10013:
		return 10013;
	case 10014:
		return 10014;
	case 10015:
		return 10015;
	case 11000:
		return 11000;
	case 11001:
		return 11001;
	case 11002:
		return 11002;
	case 11003:
		return 11003;
	case 11004:
		return 11004;
	case 11005:
		return 11005;
	case 11006:
		return 11006;
	case 11007:
		return 11007;
	case 11008:
		return 11008;
	case 11009:
		return 11009;
	case 11010:
		return 11010;
	case 11011:
		return 11011;
	case 11012:
		return 11012;
	case 11013:
		return 11013;
	case 11014:
		return 11014;
	case 11015:
		return 11015;
	case 11016:
		return 11016;
	case 11017:
		return 11017;
	case 11018:
		return 11018;
	case 11019:
		return 11019;
	case 11020:
		return 11020;
	case 11021:
		return 11021;
	case 11022:
		return 11022;
	default:
		return 12001;
	}
}

} /* extern "C" */

struct SwMoveMessageRaw {
	void *vtable;
	uint8_t label;
	uint8_t key[8];
	uint8_t first[10];
	uint8_t second[10];
	uint8_t reserved[3];
};

static void swMwMoveMessageDelete(void *message);

extern "C" int SwMwMoveMessageDone(void *message);

static void *g_swMoveMessageVtable[2] = {
	(void *)SwMwMoveMessageDone,
	(void *)swMwMoveMessageDelete,
};

static void swMwMoveMessageDelete(void *message)
{
	SwMwMoveMessageDone(message);
	::operator delete(message);
}

extern "C" {

int SwMwMoveMessageInit(void *message)
{
	SwMoveMessageRaw *m = static_cast<SwMoveMessageRaw *>(message);
	m->vtable = g_swMoveMessageVtable;
	m->label = 0;
	memset(m->key, 0, sizeof(m->key));
	memset(m->first, 0, sizeof(m->first));
	memset(m->second, 0, sizeof(m->second));
	memset(m->reserved, 0, sizeof(m->reserved));
	return 0;
}

int SwMwMoveMessageDone(void *message)
{
	SwMoveMessageRaw *m = static_cast<SwMoveMessageRaw *>(message);
	m->vtable = g_swMoveMessageVtable;
	return 0;
}

/* out-of-line forwarding entries SNC emits next to the message helpers */
extern "C" int SwMwMoveMessageInitEntry(void *message)
{
	return SwMwMoveMessageInit(message);
}

extern "C" int SwMwMoveMessageDoneEntry(void *message)
{
	return SwMwMoveMessageDone(message);
}

} /* extern "C" */
