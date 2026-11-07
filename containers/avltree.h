#ifndef __AVLTREE_H__
#define __AVLTREE_H__

#include "binarytree.h"
#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <utility>

// ============================================================================
// NODO AVL (AVLNode)
// ============================================================================
// Hereda de BinaryNodeBase para reutilizar m_pChild[2], m_parent y navegacion O(1).
// Añade m_height para el calculo del balance factor O(1).
template <typename T>
class AVLNode : public BinaryNodeBase<T, AVLNode<T>> {
public:
    using Parent = BinaryNodeBase<T, AVLNode<T>>;
    using Parent::Parent;
    size_t m_height = 1; // Hoja inicial de altura 1
};

// ============================================================================
// TRAITS PARA ARBOL AVL
// ============================================================================
template <typename T>
struct AVLTraits {
    using Node             = AVLNode<T>;
    using ForwardIterator  = BinaryTreeIterator<Node, false>;
    using BackwardIterator = BinaryTreeIterator<Node, true>;
};

template <typename T>
struct AVLTreeAscTraits : public AscendingTraits<T>, public AVLTraits<T> {};

template <typename T>
struct AVLTreeDescTraits : public DescendingTraits<T>, public AVLTraits<T> {};

// ============================================================================
// CLASE BASE AVL TREE (BaseAVLTree)
// ============================================================================
// Hereda directamente de BaseBinaryTree, reutilizando:
// - Persistencia (read/write y operator<< / operator>>)
// - Concurrencia segura (m_mutex)
// - Los 6 iteradores en 1 (In, Pre, Post x Forward, Backward)
// - Visualizacion vertical (PrintVertical / printTree)
// - Insercion y eliminacion base
// Y especializa unicamente el rebalanceo AVL y las rotaciones.
template <typename Traits, template <typename> typename... Mixins>
class BaseAVLTree : public BaseBinaryTree<Traits, Mixins...> {
public:
    using Parent     = BaseBinaryTree<Traits, Mixins...>;
    using Node       = typename Parent::Node;
    using NodePtr    = typename Parent::NodePtr;
    using value_type = typename Parent::value_type;

    BaseAVLTree() = default;
    BaseAVLTree(const BaseAVLTree& other) : Parent() {
        Parent::operator=(other);
    }
    BaseAVLTree(BaseAVLTree&& other) noexcept : Parent(std::move(other)) {}
    BaseAVLTree(std::initializer_list<std::pair<value_type, Ref>> values) : Parent() {
        for (const auto& [v, r] : values) this->push_back(v, r);
    }
    BaseAVLTree& operator=(const BaseAVLTree& other) {
        Parent::operator=(other);
        return *this;
    }
    BaseAVLTree& operator=(BaseAVLTree&& other) noexcept {
        Parent::operator=(std::move(other));
        return *this;
    }

    size_t height() const {
        std::lock_guard lock(this->m_mutex);
        return this->m_root ? this->m_root->m_height : 0;
    }

    bool isBalanced() const {
        std::lock_guard lock(this->m_mutex);
        return checkBalance(this->m_root);
    }

protected:
    // Reutiliza la insercion del arbol binario base y ejecuta rebalanceo ascendente
    NodePtr doInsert(const value_type& value, Ref ref) override {
        NodePtr node = Parent::doInsert(value, ref);
        restoreBalance(node->m_parent, true); // true = parada temprana si la altura se estabiliza
        return node;
    }

    // Reutiliza la eliminacion del arbol binario base y rebalancea desde el punto de desbalance
    void doRemove(NodePtr node) override {
        NodePtr start = this->deleteNode(node);
        restoreBalance(start, false); // en eliminacion el rebalanceo puede propagarse hasta la raiz
    }

    static size_t heightOf(NodePtr node) {
        return node ? node->m_height : 0;
    }

    // Factor de balance: altura(izq) - altura(der)
    static std::ptrdiff_t calcBalanceFactor(NodePtr node) {
        if (!node) return 0;
        return static_cast<std::ptrdiff_t>(heightOf(node->m_pChild[0])) -
               static_cast<std::ptrdiff_t>(heightOf(node->m_pChild[1]));
    }

    static void refreshHeight(NodePtr node) {
        if (!node) return;
        node->m_height = 1 + std::max(heightOf(node->m_pChild[0]), heightOf(node->m_pChild[1]));
    }

    // Rotacion parametrica de subarbol: dir = 0 (rotacion izquierda), dir = 1 (rotacion derecha)
    NodePtr rotateSubtree(NodePtr pivot, size_t dir) {
        NodePtr child  = pivot->m_pChild[1 - dir];
        NodePtr hook   = child->m_pChild[dir];
        NodePtr parent = pivot->m_parent;

        child->m_parent = parent;
        if (!parent)
            this->m_root = child;
        else
            parent->m_pChild[pivot == parent->m_pChild[1]] = child;

        child->m_pChild[dir]     = pivot;
        pivot->m_parent          = child;
        pivot->m_pChild[1 - dir] = hook;
        if (hook) hook->m_parent = pivot;

        refreshHeight(pivot);
        refreshHeight(child);
        return child;
    }

    // Redistribucion y balanceo para los 4 casos canonicos: LL, RR, LR, RL
    void restoreBalance(NodePtr node, bool earlyStop = false) {
        while (node) {
            const size_t prevH = node->m_height;
            refreshHeight(node);
            const std::ptrdiff_t bf = calcBalanceFactor(node);

            if (bf > 1) { // Desbalance hacia la izquierda
                if (calcBalanceFactor(node->m_pChild[0]) < 0)
                    rotateSubtree(node->m_pChild[0], 0); // Caso Izquierda-Derecha (LR) -> rotacion previa izq
                node = rotateSubtree(node, 1);           // Caso Izquierda-Izquierda (LL) -> rotacion der
            } else if (bf < -1) { // Desbalance hacia la derecha
                if (calcBalanceFactor(node->m_pChild[1]) > 0)
                    rotateSubtree(node->m_pChild[1], 1); // Caso Derecha-Izquierda (RL) -> rotacion previa der
                node = rotateSubtree(node, 0);           // Caso Derecha-Derecha (RR) -> rotacion izq
            }

            // Optimizacion: si la altura no cambio tras rebalancear, ningun ancestro superior se vera afectado
            if (earlyStop && node->m_height == prevH) return;
            node = node->m_parent;
        }
    }

    static bool checkBalance(NodePtr node) {
        if (!node) return true;
        const std::ptrdiff_t bf = calcBalanceFactor(node);
        if (bf < -1 || bf > 1) return false;
        return checkBalance(node->m_pChild[0]) && checkBalance(node->m_pChild[1]);
    }
};

// ============================================================================
// ALIAS DE CONVENIENCIA PARA AVL TREE
// ============================================================================
template <typename Traits>
using AVLTree = BaseAVLTree<Traits, Callable, Applicable, Searchable, ReverseCallable, Printable, Readable>;

template <typename T> using AscendingAVLTree  = AVLTree<AVLTreeAscTraits<T>>;
template <typename T> using DescendingAVLTree = AVLTree<AVLTreeDescTraits<T>>;

#endif // __AVLTREE_H__
