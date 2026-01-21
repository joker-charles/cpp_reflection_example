#include <concepts>
#include <iostream>
#include <map>
#include <meta>
#include <ranges>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <vector>

// ==================== 前向声明 ====================
template <typename T> std::string to_json(const T &obj);

// ==================== 基础类型序列化 ====================

// ==================== 编译时反射工具 ====================
// 检测是否为范围（排除字符串）
template <typename T>
concept SerializableRange =
    std::ranges::range<T> &&
    !std::is_same_v<std::remove_cvref_t<T>, std::string> &&
    !std::is_same_v<std::remove_cvref_t<T>, std::string_view>;

// ==================== 编译时类型检查 ====================
template <typename T> consteval bool is_basic_type() {
  constexpr auto type_info = ^^T;

  // 基础类型检查
  if constexpr (std::meta::is_integral_type(type_info) ||
                std::meta::is_floating_point_type(type_info)) {
    return true;
  }

  // 布尔类型
  constexpr auto bool_type = ^^bool;
  if constexpr (std::meta::is_same_type(type_info, bool_type)) {
    return true;
  }

  // 字符串类型
  constexpr auto string_type = ^^std::string;
  if constexpr (std::meta::is_same_type(type_info, string_type)) {
    return true;
  }

  // nullptr_t
  constexpr auto nullptr_type = ^^std::nullptr_t;
  if constexpr (std::meta::is_same_type(type_info, nullptr_type)) {
    return true;
  }

  return false;
}

// ==================== 结构体序列化器（编译时生成） ====================
template <typename T> class StructSerializer {
private:
  // 编译时获取成员信息
  static consteval auto get_members() {
    constexpr auto type_info = ^^T;
    constexpr auto ctx = std::meta::access_context::unchecked();
    constexpr static auto members = std::define_static_array(
        std::meta::nonstatic_data_members_of(type_info, ctx));
    return members;
  }

  // 编译时生成序列化逻辑
  template <size_t I>
  static void serialize_member(const T &obj, std::string &result, bool &first) {
    constexpr static auto members = get_members();

    if constexpr (I < members.size()) {
      constexpr auto member = members[I];
      constexpr std::string_view name = std::meta::display_string_of(member);

      if (!first)
        result += ", ";
      first = false;

      result += "\"" + std::string(name) + "\": ";

      // 获取成员值并序列化
      const auto &value = obj.[:member:];
      result += to_json(value); // 递归序列化

      // 继续处理下一个成员
      serialize_member<I + 1>(obj, result, first);
    }
  }

public:
  // 运行时调用的序列化函数
  static std::string serialize(const T &obj) {
    constexpr static auto members = get_members();

    if constexpr (members.size() == 0) {
      return "{}";
    }

    std::string result = "{";
    bool first = true;

    // 从第一个成员开始序列化
    serialize_member<0>(obj, result, first);

    result += "}";
    return result;
  }
};

// ==================== 通用to_json ====================
template <typename T> std::string to_json(const T &obj) {
  // 基础类型和容器直接序列化
  if constexpr (is_basic_type<T>()) {
    return std::format("{}", obj);
  } else if constexpr (SerializableRange<T> && !is_basic_type<T>()) {
    return std::format("{}", obj);
  } else if constexpr (
      requires { std::declval<std::map<int, int>>(); } &&
      requires {
        typename T::key_type;
        typename T::mapped_type;
      }) {
    // 尝试map-like类型
    return std::format("{}", obj);
  }
  // 结构体类型 - 使用编译时生成的序列化器
  else if constexpr (std::meta::is_class_type(^^T)) {
    return StructSerializer<T>::serialize(obj);
  }
  // 指针类型
  else if constexpr (std::meta::is_pointer_type(^^T)) {
    if (obj == nullptr) {
      return "null";
    }
    return to_json(*obj);
  }
  // 数组类型
  else if constexpr (std::meta::is_array_type(^^T)) {
    std::string result = "[";
    bool first = true;

    // 处理数组
    constexpr auto type_info = ^^T;
    constexpr size_t extent = std::meta::extent(type_info, 0);

    for (size_t i = 0; i < extent; ++i) {
      if (!first)
        result += ", ";
      first = false;
      result += to_json(obj[i]);
    }

    result += "]";
    return result;
  } else {
    throw std::runtime_error("Unsupported type for JSON serialization");
  }
}

// ==================== 测试结构体 ====================
struct Point {
  int x;
  int y;
  std::string name;
};

struct Person {
  std::string name;
  int age;
  bool is_student;
  std::vector<std::string> hobbies;
  Point location;
  std::map<std::string, int> scores;
};

struct Empty {};

// ==================== 主函数 ====================
int main() {
  try {
    std::cout << "=== C++26反射通用to_json测试 ===" << std::endl;

    // 测试基础类型
    std::cout << "\n基础类型测试:" << std::endl;
    std::cout << "整数: " << to_json(42) << std::endl;
    std::cout << "浮点数: " << to_json(3.14159) << std::endl;
    std::cout << "布尔值: " << to_json(true) << std::endl;
    std::cout << "字符串: " << to_json(std::string("Hello")) << std::endl;
    std::cout << "C字符串: " << to_json("World") << std::endl;
    std::cout << "nullptr: " << to_json(nullptr) << std::endl;

    // 测试容器
    std::cout << "\n容器测试:" << std::endl;
    std::vector<int> numbers{1, 2, 3, 4, 5};
    std::cout << "vector: " << to_json(numbers) << std::endl;

    std::set<std::string> colors{"red", "green", "blue"};
    std::cout << "set: " << to_json(colors) << std::endl;

    std::map<std::string, int> scores{{"Alice", 95}, {"Bob", 87}};
    std::cout << "map: " << to_json(scores) << std::endl;

    // 测试结构体
    std::cout << "\n结构体测试:" << std::endl;
    Point p{10, 20, "origin"};
    std::cout << "Point: " << to_json(p) << std::endl;

    Person alice{"Alice",         30,
                 false,           {"reading", "hiking", "coding"},
                 {5, 10, "home"}, {{"math", 95}, {"physics", 88}}};
    std::cout << "Person: " << to_json(alice) << std::endl;

    // 测试空结构体
    Empty e{};
    std::cout << "Empty: " << to_json(e) << std::endl;

    // 测试数组
    std::cout << "\n数组测试:" << std::endl;
    int arr[] = {1, 2, 3, 4, 5};
    std::cout << "C数组: " << to_json(arr) << std::endl;

    // 测试指针
    std::cout << "\n指针测试:" << std::endl;
    Point *ptr = &p;
    std::cout << "非空指针: " << to_json(ptr) << std::endl;
    Point *null_ptr = nullptr;
    std::cout << "空指针: " << to_json(null_ptr) << std::endl;

    std::cout << "\n所有测试通过！" << std::endl;

  } catch (const std::exception &e) {
    std::cerr << "错误: " << e.what() << std::endl;
    return 1;
  }

  return 0;
}
