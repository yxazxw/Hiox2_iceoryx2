/**
* 著作权 (C) 2018, 扬州航盛科技有限公司
* 该源代码文件受到扬州航盛科技有限公司版权保护，未经授权许可，
* 任何商业行为的个人或组织，不得抄袭、传播和修改代码内容。
*
* @author 黄涌涛, 产品研发部
* @version
* @date 2019-01-17
*
*/

#ifndef HSIGNAL_H
#define HSIGNAL_H

#include <vector>

/**
 * @brief The HSignal class
 *      该类为模板类，用于回调的绑定
 */
template<typename T>
class HSignal
{
public:
    HSignal() {
    }
    ~HSignal() {
        m_list.clear();
    }

    void connect(const T& value) {
        m_list.emplace_back(value);
    }

    template<typename ...Args>
    void operator() (Args&&...args) {
        for(int i=0; i<m_list.size(); i++) {
            T temp = m_list[i];
            temp(std::forward<Args>(args)...);
        }
    }

private:
    std::vector<T> m_list;
};

#endif // HSIGNAL_H
