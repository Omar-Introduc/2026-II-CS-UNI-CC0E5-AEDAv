#ifndef __BINARYTREE_H__
#define __BINARYTREE_H__

#include <iostream>
#include <string>
#include <sstream>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <stdexcept>
#include <utility>
#include <cstddef>
#include "GeneralNode.h"
#include "GeneralIterator.h"
#include "GeneralContainer.h"
#include "mixins.h"
#include "../utilities/printcolored.h"

// Modos de recorrido para el motor de iteracion 6-en-1
enum class TraverseMode : size_t { PreOrder = 0, InOrder = 1, PostOrder = 2 };

// ============================================================================
// NODO BASE DE ARBOL BINARIO: BinaryNodeBase
// ============================================================================
// Almacena el valor (GeneralNode) y los punteros m_pChild[0] (izq), m_pChild[1] (der) y m_parent.
// Centraliza las funciones estaticas de navegacion O(1) entre nodos.
template <typename T, typename Derived>
class BinaryNodeBase : public GeneralNode<T> {
public:
    using value_type = T;
    using Node       = Derived;
    using NodePtr    = Node*;
    using Parent     = GeneralNode<T>;
    using Parent::Parent;

    NodePtr m_pChild[2] = {nullptr, nullptr}; // 0 = izq, 1 = der
    NodePtr m_parent    = nullptr;

    template <size_t Prio>
    static NodePtr findBoundary(NodePtr node) {
        if (!node) return nullptr;
        while (node->m_pChild[Prio]) node = node->m_pChild[Prio];
        return node;
    }

    template <size_t Prio>
    static NodePtr findLeaf(NodePtr node) {
        if (!node) return nullptr;
        while (node->m_pChild[0] || node->m_pChild[1])
            node = node->m_pChild[Prio] ? node->m_pChild[Prio] : node->m_pChild[1 - Prio];
        return node;
    }

    template <size_t Prio>
    static NodePtr stepInOrder(NodePtr node) {
        constexpr size_t Second = 1 - Prio;
        if (!node) return nullptr;
        if (node->m_pChild[Second]) return findBoundary<Prio>(node->m_pChild[Second]);
        NodePtr parent = node->m_parent;
        while (parent && node == parent->m_pChild[Second]) {
            node   = parent;
            parent = parent->m_parent;
        }
        return parent;
    }

    template <size_t Prio>
    static NodePtr stepPreOrder(NodePtr node) {
        constexpr size_t Second = 1 - Prio;
        if (!node) return nullptr;
        if (node->m_pChild[Prio]) return node->m_pChild[Prio];
        if (node->m_pChild[Second]) return node->m_pChild[Second];
        NodePtr parent = node->m_parent;
        while (parent && (node == parent->m_pChild[Second] || !parent->m_pChild[Second])) {
            node   = parent;
            parent = parent->m_parent;
        }
        return parent ? parent->m_pChild[Second] : nullptr;
    }

    template <size_t Prio>
    static NodePtr stepPostOrder(NodePtr node) {
        constexpr size_t Second = 1 - Prio;
        if (!node || !node->m_parent) return nullptr;
        NodePtr parent = node->m_parent;
        if (node == parent->m_pChild[Second] || !parent->m_pChild[Second]) return parent;
        return findLeaf<Prio>(parent->m_pChild[Second]);
    }
};

// ============================================================================
// NODO DE ARBOL BINARIO ESTANDAR
// ============================================================================
template <typename T>
class BinaryTreeNode : public BinaryNodeBase<T, BinaryTreeNode<T>> {
public:
    using Parent = BinaryNodeBase<T, BinaryTreeNode<T>>;
    using Parent::Parent;
};

// ============================================================================
// ITERADOR UNIFICADO 6-EN-1: BinaryTreeIterator<NodeT, Reverse>
// ============================================================================
// Soporta los 6 recorridos en 1 sola clase:
// (InOrder, PreOrder, PostOrder) x (Ascendente, Descendente)
template <typename NodeT, bool Reverse = false>
class BinaryTreeIterator
    : public GeneralIterator<BinaryTreeIterator<NodeT, Reverse>, NodeT> {
public:
    using Node    = NodeT;
    using NodePtr = Node*;
    using MySelf  = BinaryTreeIterator<NodeT, Reverse>;
    using Parent  = GeneralIterator<MySelf, NodeT>;
    using StepFn  = NodePtr (*)(NodePtr);

private:
    StepFn m_step = nullptr;

    static NodePtr current(NodePtr node) { return node; }

    static constexpr StepFn kTraverseStart[2][3] = {
        // Sentido directo (Reverse = false)
        { &current,
          &Node::template findBoundary<0>,
          &Node::template findLeaf<0> },
        // Sentido inverso (Reverse = true)
        { &Node::template findLeaf<1>,
          &Node::template findBoundary<1>,
          &current }
    };

    static constexpr StepFn kTraverseStep[2][3] = {
        // Sentido directo (Reverse = false)
        { &Node::template stepPreOrder<0>,
          &Node::template stepInOrder<0>,
          &Node::template stepPostOrder<0> },
        // Sentido inverso (Reverse = true)
        { &Node::template stepPostOrder<1>,
          &Node::template stepInOrder<1>,
          &Node::template stepPreOrder<1> }
    };

public:
    explicit BinaryTreeIterator(NodePtr ptr = nullptr, StepFn step = &Node::template stepInOrder<Reverse ? 1 : 0>)
        : Parent(ptr), m_step(step) {}

    static MySelf create(NodePtr root, TraverseMode mode) {
        if (!root) return MySelf(nullptr, nullptr);
        const auto idx = static_cast<size_t>(mode);
        return MySelf(kTraverseStart[Reverse ? 1 : 0][idx](root), kTraverseStep[Reverse ? 1 : 0][idx]);
    }

    MySelf& operator++() {
        if (this->m_ptr && m_step) this->m_ptr = m_step(this->m_ptr);
        else this->m_ptr = nullptr;
        return *this;
    }
};

template <typename Node>
using BinaryTreeForwardIterator = BinaryTreeIterator<Node, false>;

template <typename Node>
using BinaryTreeBackwardIterator = BinaryTreeIterator<Node, true>;

// ============================================================================
// TRAITS DEL ARBOL BINARIO
// ============================================================================
template <typename T>
struct BinaryTreeTraits {
    using Node             = BinaryTreeNode<T>;
    using ForwardIterator  = BinaryTreeForwardIterator<Node>;
    using BackwardIterator = BinaryTreeBackwardIterator<Node>;
};

template <typename T>
struct BinaryTreeAscTraits : public AscendingTraits<T>, public BinaryTreeTraits<T> {};

template <typename T>
struct BinaryTreeDescTraits : public DescendingTraits<T>, public BinaryTreeTraits<T> {};

// ============================================================================
// CLASE BASE BINARY TREE (BaseBinaryTree)
// ============================================================================
template <typename Traits, template <typename> typename... Mixins>
class BaseBinaryTree;

template <typename Traits>
using BinaryTree = BaseBinaryTree<Traits, Callable, Applicable, Searchable, ReverseCallable, Printable, Readable>;

template <typename Traits, template <typename> typename... Mixins>
class BaseBinaryTree : public GeneralContainer<Traits, Mixins...> {
public:
    using MySelf           = BaseBinaryTree;
    using Parent           = GeneralContainer<Traits, Mixins...>;
    using typename Parent::value_type;
    using typename Parent::Node;
    using typename Parent::NodePtr;
    using typename Parent::ForwardIterator;
    using BackwardIterator = typename Traits::BackwardIterator;
    using Compare          = typename Traits::Compare;

protected:
    using Parent::m_mutex;
    NodePtr m_root = nullptr;
    size_t  m_size = 0;

    NodePtr internal_insert(NodePtr& node, const value_type& value, Ref ref, NodePtr parent = nullptr);
    void clear_recursive(NodePtr node);
    NodePtr searchNode(const value_type& value) const;
    void replaceSubtree(NodePtr target, NodePtr replacement);
    NodePtr deleteNode(NodePtr node);

    // Hooks virtuales NVI para especializar en clases derivadas (como AVL)
    virtual NodePtr doInsert(const value_type& value, Ref ref);
    virtual void doRemove(NodePtr node);

public:
    BaseBinaryTree() = default;
    BaseBinaryTree(std::initializer_list<std::pair<value_type, Ref>> values) {
        for (const auto& [v, r] : values) push_back(v, r);
    }
    BaseBinaryTree(const BaseBinaryTree& another) { *this = another; }
    BaseBinaryTree(BaseBinaryTree&& another) noexcept { *this = std::move(another); }
    virtual ~BaseBinaryTree() { clear(); }

    void insert(const value_type& value, Ref ref = Ref{}) {
        std::lock_guard lock(this->m_mutex);
        doInsert(value, ref);
    }

    void remove(const value_type& value);

    void push_back(const value_type& value, Ref ref = Ref{}) override {
        insert(value, ref);
    }

    void clear() override;

    size_t size() const {
        std::lock_guard lock(this->m_mutex);
        return m_size;
    }

    bool empty() const override {
        std::lock_guard lock(this->m_mutex);
        return m_root == nullptr;
    }

    NodePtr GetRoot() const {
        std::lock_guard lock(this->m_mutex);
        return m_root;
    }

    size_t height() const {
        std::lock_guard lock(this->m_mutex);
        return calcSubtreeHeight(m_root);
    }

    static size_t calcSubtreeHeight(NodePtr node) {
        if (!node) return 0;
        return 1 + std::max(calcSubtreeHeight(node->m_pChild[0]), calcSubtreeHeight(node->m_pChild[1]));
    }

    // Iteradores In-Order estandar
    ForwardIterator begin() const override { return begin(TraverseMode::InOrder); }
    ForwardIterator end()   const override { return ForwardIterator(nullptr); }

    BackwardIterator rbegin() const { return rbegin(TraverseMode::InOrder); }
    BackwardIterator rend()   const { return BackwardIterator(nullptr); }

    // Generacion de iteradores segun el modo deseado
    ForwardIterator begin(TraverseMode mode) const {
        std::lock_guard lock(this->m_mutex);
        return ForwardIterator::create(m_root, mode);
    }

    BackwardIterator rbegin(TraverseMode mode) const {
        std::lock_guard lock(this->m_mutex);
        return BackwardIterator::create(m_root, mode);
    }

    // Rangos comodos para bucles for-each en los 6 recorridos
    template <bool Reverse>
    class RangeView {
        using Iter = BinaryTreeIterator<Node, Reverse>;
        Iter m_begin, m_end;
    public:
        RangeView(Iter b, Iter e) : m_begin(b), m_end(e) {}
        Iter begin() const { return m_begin; }
        Iter end()   const { return m_end; }

        template <typename Func, typename... Args>
        decltype(auto) call(Func func, Args&&... args) {
            return ::call(m_begin, m_end, std::forward<Func>(func), std::forward<Args>(args)...);
        }
    };

    auto in_order() const          { return RangeView<false>(begin(TraverseMode::InOrder), end()); }
    auto pre_order() const         { return RangeView<false>(begin(TraverseMode::PreOrder), end()); }
    auto post_order() const        { return RangeView<false>(begin(TraverseMode::PostOrder), end()); }
    auto reverse_in_order() const  { return RangeView<true>(rbegin(TraverseMode::InOrder), rend()); }
    auto reverse_pre_order() const { return RangeView<true>(rbegin(TraverseMode::PreOrder), rend()); }
    auto reverse_post_order() const{ return RangeView<true>(rbegin(TraverseMode::PostOrder), rend()); }

    // Visualizacion del arbol
    void printTree(std::ostream& os = std::cout) const;
    void PrintVertical(std::ostream& os = std::cout) const { printTree(os); }

    BaseBinaryTree& operator=(const BaseBinaryTree& another);
    BaseBinaryTree& operator=(BaseBinaryTree&& another) noexcept;
};

// ============================================================================
// IMPLEMENTACION DE BaseBinaryTree
// ============================================================================

template <typename Traits, template <typename> typename... Mixins>
auto BaseBinaryTree<Traits, Mixins...>::internal_insert(NodePtr& node, const value_type& value, Ref ref, NodePtr parent) -> NodePtr {
    if (!node) {
        node = new Node(value, ref);
        node->m_parent = parent;
        ++m_size;
        return node;
    }
    const size_t branch = Compare()(node->getValue(), value) ? 1 : 0;
    return internal_insert(node->m_pChild[branch], value, ref, node);
}

template <typename Traits, template <typename> typename... Mixins>
auto BaseBinaryTree<Traits, Mixins...>::doInsert(const value_type& value, Ref ref) -> NodePtr {
    return internal_insert(m_root, value, ref, nullptr);
}

template <typename Traits, template <typename> typename... Mixins>
auto BaseBinaryTree<Traits, Mixins...>::searchNode(const value_type& value) const -> NodePtr {
    NodePtr curr = m_root;
    while (curr) {
        if (Compare()(value, curr->getValue())) {
            curr = curr->m_pChild[0];
        } else if (Compare()(curr->getValue(), value)) {
            curr = curr->m_pChild[1];
        } else {
            return curr;
        }
    }
    return nullptr;
}

template <typename Traits, template <typename> typename... Mixins>
void BaseBinaryTree<Traits, Mixins...>::replaceSubtree(NodePtr target, NodePtr replacement) {
    if (!target->m_parent) {
        m_root = replacement;
    } else {
        target->m_parent->m_pChild[target == target->m_parent->m_pChild[1]] = replacement;
    }
    if (replacement) replacement->m_parent = target->m_parent;
}

template <typename Traits, template <typename> typename... Mixins>
auto BaseBinaryTree<Traits, Mixins...>::deleteNode(NodePtr node) -> NodePtr {
    NodePtr balance_start = nullptr;

    if (!node->m_pChild[0] || !node->m_pChild[1]) {
        NodePtr child  = node->m_pChild[0] ? node->m_pChild[0] : node->m_pChild[1];
        NodePtr parent = node->m_parent;
        replaceSubtree(node, child);
        balance_start = parent;
    } else {
        NodePtr successor = node->m_pChild[1];
        while (successor->m_pChild[0])
            successor = successor->m_pChild[0];

        NodePtr succ_parent = successor->m_parent;
        if (succ_parent != node) {
            replaceSubtree(successor, successor->m_pChild[1]);
            successor->m_pChild[1] = node->m_pChild[1];
            successor->m_pChild[1]->m_parent = successor;
            balance_start = succ_parent;
        } else {
            balance_start = successor;
        }

        replaceSubtree(node, successor);
        successor->m_pChild[0] = node->m_pChild[0];
        successor->m_pChild[0]->m_parent = successor;
    }

    delete node;
    return balance_start;
}

template <typename Traits, template <typename> typename... Mixins>
void BaseBinaryTree<Traits, Mixins...>::doRemove(NodePtr node) {
    deleteNode(node);
}

template <typename Traits, template <typename> typename... Mixins>
void BaseBinaryTree<Traits, Mixins...>::remove(const value_type& value) {
    std::lock_guard lock(this->m_mutex);
    NodePtr node = searchNode(value);
    if (!node)
        throw std::out_of_range("BinaryTree::remove: elemento no encontrado");
    doRemove(node);
    --m_size;
}

template <typename Traits, template <typename> typename... Mixins>
void BaseBinaryTree<Traits, Mixins...>::clear() {
    std::lock_guard lock(this->m_mutex);
    clear_recursive(m_root);
    m_root = nullptr;
    m_size = 0;
}

template <typename Traits, template <typename> typename... Mixins>
void BaseBinaryTree<Traits, Mixins...>::clear_recursive(NodePtr node) {
    if (!node) return;
    clear_recursive(node->m_pChild[0]);
    clear_recursive(node->m_pChild[1]);
    delete node;
}

template <typename Traits, template <typename> typename... Mixins>
void BaseBinaryTree<Traits, Mixins...>::printTree(std::ostream& os) const {
    static const Color levelColors[] = {
        Color::Cyan, Color::Green, Color::Yellow,
        Color::Blue, Color::Magenta, Color::Red
    };

    std::lock_guard lock(this->m_mutex);
    if (!m_root) return;

    struct NodeLayout {
        size_t x, mid_x, y;
        std::string text;
    };

    std::unordered_map<NodePtr, NodeLayout> layout;
    size_t canvas_w = 0, tree_depth = 0;

    for (auto it = begin(TraverseMode::InOrder); it != end(); ++it) {
        NodePtr curr = &*it;
        std::ostringstream ss;
        ss << curr->getValue();
        std::string txt = ss.str();

        size_t depth = 0;
        for (NodePtr p = curr->m_parent; p; p = p->m_parent) ++depth;

        layout[curr] = {canvas_w, canvas_w + txt.size() / 2, depth, txt};
        canvas_w += txt.size() + 1;
        tree_depth = std::max(tree_depth, depth + 1);
    }

    std::vector<std::vector<std::string>> grid(2 * tree_depth - 1, std::vector<std::string>(canvas_w, " "));

    for (const auto& [node, item] : layout) {
        const size_t row = item.y * 2;
        for (size_t i = 0; i < item.text.size(); ++i)
            grid[row][item.x + i] = std::string(1, item.text[i]);

        NodePtr left = node->m_pChild[0], right = node->m_pChild[1];
        if (!left && !right) continue;

        const size_t left_x  = left  ? layout.at(left).mid_x  : item.mid_x;
        const size_t right_x = right ? layout.at(right).mid_x : item.mid_x;
        auto& link_row = grid[row + 1];

        for (size_t col = left_x; col <= right_x; ++col) link_row[col] = "─";
        if (left)  link_row[left_x]  = "┌";
        if (right) link_row[right_x] = "┐";
        link_row[item.mid_x] = (left && right) ? "┴" : (left ? "┘" : "└");
    }

    for (size_t r = 0; r < grid.size(); ++r) {
        const auto& line = grid[r];
        size_t len = line.size();
        while (len > 0 && line[len - 1] == " ") --len;

        std::string out;
        for (size_t c = 0; c < len; ++c) out += line[c];
        PrintColored(os, out, levelColors[(r / 2) % 6]);
    }
}

template <typename Traits, template <typename> typename... Mixins>
auto BaseBinaryTree<Traits, Mixins...>::operator=(const BaseBinaryTree& another) -> BaseBinaryTree& {
    if (this == &another) return *this;
    std::scoped_lock lock(this->m_mutex, another.m_mutex);
    clear();
    // Reconstruccion en PreOrder para clonar exactamente la topologia
    for (auto it = ForwardIterator::create(another.m_root, TraverseMode::PreOrder); it != ForwardIterator(nullptr); ++it) {
        push_back((*it).getValue(), (*it).getRef());
    }
    return *this;
}

template <typename Traits, template <typename> typename... Mixins>
auto BaseBinaryTree<Traits, Mixins...>::operator=(BaseBinaryTree&& another) noexcept -> BaseBinaryTree& {
    this->move_from(another, [&]{
        m_root = std::exchange(another.m_root, nullptr);
        m_size = std::exchange(another.m_size, 0);
    });
    return *this;
}

template <typename T> using AscendingBinaryTree  = BinaryTree<BinaryTreeAscTraits<T>>;
template <typename T> using DescendingBinaryTree = BinaryTree<BinaryTreeDescTraits<T>>;

#endif // __BINARYTREE_H__
