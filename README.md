# STM32 ����״̬�������Զ�����֤ƽ̨

��Ʒ�ֿ⣺[qiushuo66/stm32-can](https://github.com/qiushuo66/stm32-can)���ֿ������� CAN����ǰ M0 ��δʵ�� CAN ͨ�ţ����巶Χ���¡�

ͨ��һ����ģ�⳵�ſ�����������Сʵ�飬�� MCU �����߼��������⡢��Ԫ���Ժ�������������������γɿɸ��ֵ���ְ��Ʒ��ʵ������ɱ���Ŀ���ж��壬������������ҵͨ�ñ�׼��

**��ǰ��� M0������ C99 ״̬����20 �� PC ��Ԫ���ԡ������ű��Ϳ����ĵ���** ���� Windows 11 + MinGW GCC 15.1.0 ʵ������ **20/20 ����ͨ����48 �μ�顢0 ʧ��**��STM32 �弶���̡�����������Ӳ����ʾ��δ��ɡ�

## ��Ʒ����뵱ǰ״̬

| ���� | ��ǰ״̬����� |
| --- | --- |
| �����߼� | **��ʵ��**��[ͷ�ļ�](include/body_control.h)��[ʵ��](src/body_control.c)���� GPIO/HAL/RTOS ������ |
| PC ��֤ | **���� Windows PC ����**��[���Դ���](tests/test_body_control.c)��[ִ�б���](docs/test-report.md)��[����������ӳ��](docs/test-plan.md)�� |
| STM32 ʵ�� | **����֤**���ͺ��ݰ� STM32F103C8T6 �滮���Ⱥ˶�ʵ�Keil ���롢���غ� GPIO �Դ���顣 |
| Ӳ����ʾ | **�����**����ǰû��ʵ����Ƶ��弶���Ա��棻�������ڴ˴�������ʵ���ӡ�׼������� [Ӳ���ĵ�](docs/hardware.md)�� |
| GitHub Actions | ������ Ubuntu PC ���ԣ�ʵ���ƶ����н���� [Actions](https://github.com/qiushuo66/stm32-can/actions)���뱾�غ�ʵ�����ֱ��¼�� |
| GitHub ���� | �����ֿ⣺[qiushuo66/stm32-can](https://github.com/qiushuo66/stm32-can)��Ĭ�Ϸ�֧ `main`��[������¼��ά����ʽ](docs/publishing.md)�� |
| ��һ�׶� | **�ƻ�ʵ�� M1**��ȷ�ϰ忨�� Keil �������ٽ��밴����LED �����ʱ����[����·�ߺ���һ�� 5 Сʱ����](docs/roadmap.md)�� |

## �����������֤

��Ҫ **Python 3 ��֧�� C99 �� GCC**�������� PATH �С������ű�ֻ�� Python ��׼�⣻C ���Բ����� Unity�������������������ء�������֤��׼ȷ�汾�� [ִ�б���](docs/test-report.md)��

### Windows PowerShell

��¡�ֿ�����ֿ��Ŀ¼��ִ�У�

```powershell
git clone https://github.com/qiushuo66/stm32-can.git
cd stm32-can
python tools/run_tests.py
```

������ʹ�� Python Launcher���ɸ�Ϊ `py -3 tools/run_tests.py`������������ PATH ʱ��ָ��ʵ��λ�ã�

```powershell
python tools/run_tests.py --cc 'D:\your-toolchain\bin\gcc.exe'
```

### Ubuntu / Linux

���Ѱ�װ Python 3 �� GCC �Ļ����У�

```sh
python3 tools/run_tests.py
```

�����������������α���ʵ���� Windows��Ubuntu �������δ��֤��

### ������ Python��ֱ�ӱ��� C

Windows PowerShell���ڲֿ��Ŀ¼ִ�У�

```powershell
New-Item -ItemType Directory -Force build | Out-Null
gcc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -Iinclude src/body_control.c tests/test_body_control.c -o build/body_control_tests.exe
if ($LASTEXITCODE -eq 0) { .\build\body_control_tests.exe }
```

Linux��

```sh
mkdir -p build
gcc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -Iinclude src/body_control.c tests/test_body_control.c -o build/body_control_tests
./build/body_control_tests
```

����������� PASS/FAIL��ȫ��ͨ��ʱĩ��Ϊ��

```text
RESULT: 20/20 tests passed, 48 checks, 0 failed
```

�ű��ȱ��������У����������ʧ��ʱ���ط��㣻����ʧ�ܲ���ִ�оɶ����ơ�����������־д�� `build/test-results.txt`������Ŀ¼���ύ��ʹ������ C ������Ϊ�˱����Ķ���������������ʧ�ܼ�鲻�� `NDEBUG` Ӱ�죻��ģ����������� Unity��

## �װ���Ϊ

- �ϵ�Ϊ�Զ�ģʽ���Źء�����K1 ��һ����Ч�¼��л���״̬��
- K2 ��һ����Ч�¼����Զ� �� ǿ�ƿ� �� ǿ�ƹ� �� �Զ�ѭ����
- �Զ�ģʽ�����������ƣ�����ת���ź󱣳����ƣ����� 3000 ms Ϩ�ơ�
- ��ʱ�ڼ��ؿ���ȡ��Ϩ�ƣ��ظ�������Ų��Ƴ�ԭ���ޡ�
- ����ǿ��ģʽ����ɼ�ʱ��ǿ��ģʽ���ֵ������ͬʱ��¼��״̬��
- �����Զ�ʱ����ǰ��״̬���������Ź���������ơ�

������š����պ͵���Լ���� [����](docs/requirements.md)�����߼��ӿڽ����ⲿ `uint32_t` ����ֵ���������ڵ��ں�ĵ�һ�� `tick` ���¼�����ʱ�������������û�к�̨��ʱ�̡߳�����ֱ��ע��ʱ�䣬����ÿ��������ʵ�ȴ� 3 �롣���������������ں����������֤��

## �������ĵ�����

```text
include/body_control.h       ״̬���ӿ������Լ��
src/body_control.c           �� C ״̬��
tests/test_body_control.c    20 ����Ϊ��߽�����
tools/run_tests.py           ��׼�⹹����������
.github/workflows/          ������ PC ���Ե� CI
docs/requirements.md        ����������������
docs/design.md              ״̬���ӿڡ���ʱ�뽲��ʾ��
docs/test-plan.md            ���Է�Χ������ӳ��
docs/test-report.md          ��ʵ��ִ�еĽ��
docs/hardware.md             Ӳ���嵥�ʹ��˶���
docs/roadmap.md              ѧϰ�����������������Գɹ�
AGENTS.md                   ������������֤Լ��
```

������Ӳ��ͨ�����¼���ʱ�䡢��״̬�����ӣ���ϸ���ͼ� [����ĵ�](docs/design.md)��Ŀǰ������ HAL��FreeRTOS��CAN �����ռλ���롣

## ����������չʾ�ھ�

��Ŀ���� MCU ���������ʵϰѧϰ����ÿ��Լ 5 Сʱ��СĿ���ƽ����������ΰ��Ű弶���롢���ڡ�CAN ����/�ϱ�/����/��ʱ���������ʵ�顢Python ���ܲ��Ա��桢FreeRTOS ����Դѹ������������ UDS������ CAN ·�ɼ� Docker��Bootloader��OTA��LIN��Ethernet Ϊ������չ�����Ϲ��ܵ�ǰ��Ϊ�ƻ������ [·��](docs/roadmap.md)��

ÿ��������Ϊͬ���������󡢲��Ժ�˵�����ֱ��¼��ʵ�֡�PC �Ѳ��ԡ�STM32 ʵ������֤���ƻ�ʵ�֡��ƶ�ͨ��ֻ֤���ô��ƶ����з�Χ����������Ƶ�ͱ���ʼ��������֤��Ϊ׼��

## ������Ŀ���ܣ���ǰ M0��

������Ӳ������� C99 ���ŵƿ���״̬����ʵ���Զ�/ǿ��ģʽ�� 3000 ms ��ʱ���ƣ�ͨ��ģ��ʱ���д 20 ����Ԫ���ԣ����Ǳ߽硢ģʽ�л����ظ��¼��ͼ�ʱ���ƣ��� Windows PC ����֤ͨ��������������׷�١�����ĵ��� GitHub Actions PC �������̡�STM32 �� CAN ����Ϊ�����ƻ���
