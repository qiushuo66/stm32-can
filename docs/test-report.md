# M0 PC ����ִ�б���

## ���ν���

2026-11-29��Asia/Shanghai�����ڵ�ǰ�û����Ե� Windows ����ִ�� `python tools/run_tests.py`����Դ������벢���У�**20/20 ����ͨ����48 �μ�飬0 ʧ��**������Ͳ����˳����Ϊ 0��

���� PC �� C �߼���֤����δ�� STM32 ʵ���ϱ��롢���ػ���֤��Ҳδ��֤ Keil ���̡�����������GPIO �Ͱ弶��ʱ��

## ����������

| ��Ŀ | ʵ�ʼ�¼ |
| --- | --- |
| ����ϵͳ | Windows 11��Python ���� `Windows-11-10.0.22631-SP0` |
| ������ | MinGW-Builds GCC 15.1.0��`x86_64-mcf-seh-rev0` |
| Python | 3.12.7 |
| ���Լ�����ѡ�� | C99��`-Wall -Wextra -Werror -pedantic -O2` |
| ִ��λ�� | �ֿ��Ŀ¼ |
| ������� | `python tools/run_tests.py` |
| ����������־ | `build/test-results.txt`���ű�ÿ���������ɣ��ѱ� Git ���� |

����ִ��ժҪ��Ӧ�װ� `include/`��`src/` �� `tests/`�������� `stm32-can` ʱ��ЩԴ��δ�Ķ��������޸ĺ�Ӧ�������в����¼�¼�����˵��Ծ���·��δ���빫�����档

```text
[PASS] TC-001 default_state
[PASS] TC-002 k1_toggles_door
[PASS] TC-003 k2_cycles_modes
[PASS] TC-004 opening_lights_immediately
[PASS] TC-005 closing_starts_delay
[PASS] TC-006 before_deadline_2999
[PASS] TC-007 at_deadline_3000
[PASS] TC-008 after_deadline_3001
[PASS] TC-009 reopening_cancels_delay
[PASS] TC-010 pending_to_force_on
[PASS] TC-011 pending_to_force_off
[PASS] TC-012 forced_modes_track_door
[PASS] TC-013 return_auto_open
[PASS] TC-014 return_auto_closed
[PASS] TC-015 repeated_close_keeps_deadline
[PASS] TC-016 initially_closed_does_not_delay
[PASS] TC-017 clock_wraparound
[PASS] TC-018 late_poll_expires_delay
[PASS] TC-019 reclose_starts_new_delay
[PASS] TC-020 instances_are_independent
RESULT: 20/20 tests passed, 48 checks, 0 failed
Exit code: 0
```

## ����ʧ���˳���֤

ͬ���ڲֿ������ʱ�����У�����ʱ������ 3000 ��Ϊ 3001 ms�����ֽ������Բ��䣬����ͬ�ϸ�ѡ����롣�����˳���Ϊ 0�����в����˳���Ϊ **1**��14/20 ͨ����TC-002��TC-007��TC-015��TC-017��TC-019��TC-020 ʧ�ܡ�

����֤֤�������ܼ����һ����ʱ�߽���󣬲����򹹽�/CI ����ʧ�ܣ����������������ʻ�����ȱ��ȫ���ɼ�����������������ʱ����������������Ϊ 3000 ms������� 20/20 �����Ӧ����Դ�롣

## ����������

����������ӳ��� [test-plan.md](test-plan.md)������Ĭ��״̬��K1/K2 �߼��¼���3000 ms ǰ/����/֮���ؿ��š�ǿ��ģʽ�������Զ����ظ����š��¹����غ� 32 λ��ʱ���ơ�ʱ���ǲ���ע�����ֵ��û����������ʵ�ȴ���

| ��֤�� | ״̬ |
| --- | --- |
| Windows GCC ���뼰 PC ���߼����� | ��ִ�У�ͨ�� |
| Ubuntu ��������ظ��� | ��ִ�� |
| GitHub Actions Ubuntu PC ���� | �����ã���������δ��¼�ƶ�ִ�н������ֿ� Actions ��ȡʵ��״̬ |
| Keil ���̱��롢���غ͵��� | ��ִ�� |
| STM32 �ͺš����ߡ��������������ʵ����ʱ | ��ȷ��/��ʵ����֤ |
| ���ڡ�CAN��RTOS��UDS��·�ɡ�Docker��OTA/LIN/Ethernet | �ƻ�ʵ�֣�δ���й�����֤ |
| ʵ����Ƶ���弶���Ա��� | ������ |

���ν�����ṩӲ����Ӧʱ�䡢�����ʰٷֱȡ���Դռ�û�ͨ��������֤�ݡ���������ʧ��ʱ�������������롢����/ʵ�ʡ��˳����ԭʼ��־���ٶ�λ�޸���
