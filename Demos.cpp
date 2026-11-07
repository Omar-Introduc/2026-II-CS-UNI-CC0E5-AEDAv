#include <iostream>
#include <fstream> // ofstream para escribir en archivo
#include <string>
#include <thread>
#include <vector>
#include "foreach.h"
#include "containers/vector.h"
#include "containers/linkedlist.h"
#include "containers/doublelinkedlist.h"
#include "containers/circularlinkedlist.h"
#include "containers/circulardoublelinkedlist.h"
#include "containers/Heap.h"
#include "containers/binarytree.h"
#include "containers/avltree.h"
#include "utilities/printcolored.h"
#include "Demos.h"
using namespace std;

void AddOne(GeneralNode<TX> &node) {
    node.value() += 1;
}

template <typename T>
void AddX(GeneralNode<T> &node, T x) {
    node.value() += x;
}

void Square(GeneralNode<TX> &node) {
    node.value() *= node.value();
}

template <typename T>
void ModX(GeneralNode<T> &node, T x) {
    node.value() %= x;
}

// Predicado generico para FirstThat/call: true si el valor del nodo es
// mayor que 'threshold'. Generico en Node y T para servir tanto a
// Vector<VectorAscTraits<TX>> (int) como a Vector<VectorAscTraits<string>>.
template <typename Node, typename T>
bool IsGreaterThan(Node &node, T threshold) {
    return node.getValue() > threshold;
}

template <typename Node>
void PrintNode(Node &node, ostream &os) {
    os << node << " ";
}
const TX NThreads = 5;

// Inserta secuencialmente cada pareja (valor, ref) de 'values' en el
// Container, una por una. La insercion concurrente queda aislada en
// DemoRaceCondition(), que es donde se estudia esa problematica.
template <typename Container>
void InsertElements(Container &container,
                     const vector<pair<typename Container::value_type, Ref>> &values) {
    for (const auto &v : values)
        container.push_back(v.first, v.second);
}

template <typename Container>
void TestContainer(Container &container,
                    const vector<pair<typename Container::value_type, Ref>> &values,
                    const string &filename) {
    InsertElements(container, values);

    // Impresion usando operador de inserción
    cout << "Container using operator<<: ";
    cout << container;
    cout << endl;

    // Escritura hacia un archivo, en modo append para acumular cada estado
    // (el archivo se deja vacio una vez al inicio, ver DemoVector)
    ofstream of(filename, ios::app);
    of << container;
    of << endl;
    of.close();

    // Escritura en pantalla usando cout directamente (operator<<)
    cout << "Container using cout directly: ";
    cout << container << endl;
}

// Prueba los recorridos del Container hacia adelante (begin/end) y hacia
// atras (rbegin/rend) solamente, imprimiendo los elementos en cada sentido.
template <typename Container>
void TestTraversal(Container &container) {
    using Node = typename Container::Node;

    cout << "Forward traversal:  [";
    container.call(PrintNode<Node>, cout);
    cout << "]" << endl;

    cout << "Backward traversal: [";
    container.rcall(PrintNode<Node>, cout);
    cout << "]" << endl;

    // Prueba de call()/FirstThat() con valor de retorno: busca el primer
    // nodo cuyo valor sea mayor que el del primer elemento del container.
    if (!container.empty()) {
        auto threshold = (*container.begin()).getValue();
        try {
            Node &found = container.FirstThat(IsGreaterThan<Node, decltype(threshold)>, threshold);
            cout << "FirstThat (primer valor > " << threshold << "): " << found << endl;
        } catch (const exception &e) {
            cout << "FirstThat: ningun valor es mayor que " << threshold << " (" << e.what() << ")" << endl;
        }
    }
}

// Prueba los recorridos hacia únicamente hacia adelante, especialmente para una LinkedList
template <typename Container>
void TestForwardTraversal(Container &container){
    using Node = typename Container::Node;

    cout << "Prueba de función call con std::cout para LinkedList [";
    container.call(PrintNode<Node>, cout);
    cout << "]" << endl;

    cout << "Prueba de uso de iteradores para impresión: [";
    for (auto &&node : container)
        cout << node << " ";
    cout << "]" << endl;

    // Prueba de FirstThat(): primer nodo cuyo valor sea mayor que el primero
    if (container.begin() != container.end()) {
        auto threshold = (*container.begin()).getValue();
        try {
            Node &found = container.FirstThat(IsGreaterThan<Node, decltype(threshold)>, threshold);
            cout << "FirstThat (primer valor > " << threshold << "): " << found << endl;
        } catch (const exception &e) {
            cout << "FirstThat: ningun valor es mayor que " << threshold << " (" << e.what() << ")" << endl;
        }
    }
}

void DemoVector() {
    PrintColored(cout, "Pruebas del contenedor Vector", Color::Yellow);
    // Dejamos los archivos vacios para que TestContainer acumule (append)
    // el estado del container tras cada paso
    ofstream("vector.txt", ios::trunc).close();

    // Cada elemento es una pareja (valor, ref) que se guarda en un Node;
    // el constructor initializer_list arma el Vector inicial de una vez
    Vector<VectorAscTraits<TX>> vec({{0, 10}, {1, 11}, {2, 12}, {3, 13}, {4, 14}});
    TestContainer(vec, {{5, 15}, {6, 16}, {7, 17}, {8, 18}, {9, 19}}, "vector.txt");
    TestTraversal(vec);

    ofstream("vector_str.txt", ios::trunc).close();
    Vector<VectorAscTraits<string>> strVec;
    TestContainer(strVec, {{"Hello", 1}, {"World", 2}}, "vector_str.txt");
    TestTraversal(strVec);
}

void TestCustomVector() {
    BaseVector<VectorAscTraits<TX>, Callable, Applicable, Searchable, ReverseCallable> vec({{0, 10}, {1, 11}, {2, 12}, {3, 13}, {4, 14}});

}

void DemoCustomContainer() {
    TestCustomVector();
}

// Insertamos muchos elementos (generados en un loop, no a mano)
// concurrentemente y comparamos cuantos deberian haber entrado contra
// cuantos entraron realmente. Si push_back no estuviera sincronizado
// (sin el mutex/lock_guard actual) esto perderia inserciones o crashearia;
// con el mutex protegiendo push_back/resize, deberia dar siempre 0 perdidas.
void DemoRaceCondition() {
    const size_t N = 200000;

    vector<pair<TX, Ref>> values(N);
    for (size_t i = 0; i < N; ++i)
        values[i] = {static_cast<TX>(i), static_cast<Ref>(i)};

    Vector<VectorAscTraits<TX>> vec;

    // Insercion concurrente: NThreads workers insertando en paralelo sobre
    // el mismo Vector, cada uno con un subconjunto entrelazado (stride)
    size_t n = values.size();
    vector<thread> workers;
    for (size_t t = 0; t < NThreads; ++t) {
        workers.emplace_back([&vec, &values, n, t](){
            for (size_t i = t; i < n; i += NThreads)
                vec.push_back(values[i].first, values[i].second);
        });
    }
    for (auto &worker : workers)
        worker.join();

    TXX expectedSum = 0;
    for (auto &v : values) expectedSum += v.first;

    TXX actualSum = 0;
    for (size_t i = 0; i < vec.size(); ++i) actualSum += vec[i].getValue();

    cout << "DemoRaceCondition: se esperaban " << N << " elementos, "
         << "el Vector quedo con " << vec.size() << endl;
    cout << "  suma esperada = " << expectedSum
         << ", suma obtenida = " << actualSum << endl;

    if (vec.size() != N || actualSum != expectedSum)
        cout << "  *** Race condition detectada: se perdieron inserciones (push_back / resize sin sincronizar) ***" << endl;
    else
        cout << "  No se perdio ningun elemento: el mutex de push_back/resize "
             << "sincroniza correctamente las inserciones concurrentes" << endl;
}

template <typename Container>
void TestLinkedList(Container &list, const string &filename) {
    ofstream(filename, ios::trunc).close();

    // Pruebas de push_back
    TestContainer(list, {{5, 15}, {1, 11}, {8, 18}, {3, 13}}, filename);
    TestForwardTraversal(list);

    InsertElements(list, {{0, 10}, {1, 11}, {2, 12}, {3, 13}, {4, 14}});

    // Pruebas de insert
    list.insert(4, 12);
    list.insert(11, 20);
    list.insert(7, 6);
    cout << "Lista luego de hacer 3 inserts: " << list << endl;

    // Prueba de ApplyFunction
    list.ApplyFunction(AddOne);
    cout << "Lista tras usar AddOne a sus elementos: " << list << endl;
    list.ApplyFunction(AddX<TX>, TX(10));
    cout << "Lista tras usar AddX(10) a sus elementos: " << list << endl;

    // Prueba de clear
    list.clear();
    cout << "Lista luego de usar clear: " << list << endl;
    list.push_back(10, 2);
    cout << "Lista luego de un nuevo push_back: " << list << endl;

    // Prueba de lectura y asignacion (operator=)
    Container new_list;
    ifstream in(filename);
    in >> new_list;
    in.close();
    cout << "Lista leida desde archivo: " << new_list << endl;
    TestForwardTraversal(new_list);

    list = new_list;
}

template <typename DoubleContainer>
void TestDoubleLinkedListSpecifics(DoubleContainer &list) {
    TestTraversal(list);

    list.clear();
    list.insert(5, 50);
    list.insert(1, 10);
    list.insert(9, 90);
    list.insert(6, 60);
    cout << "Lista tras inserts en cabeza, cola y medio: " << list << endl;
    TestTraversal(list);
}

void DemoLinkedList()
{
    cout << "\n";
    PrintColored(cout, "Pruebas para LinkedList", Color::Yellow);
    LinkedList<LinkedListAscTraits<TX>> list;
    TestLinkedList(list, "linkedlist.txt");

    cout << "\n";
    PrintColored(cout, "Pruebas para DoubleLinkedList", Color::Yellow);
    DoubleLinkedList<DoubleLinkedListAscTraits<TX>> dlist;
    TestLinkedList(dlist, "doublelinkedlist.txt");
    TestDoubleLinkedListSpecifics(dlist);

    cout << "\n";
    PrintColored(cout, "Pruebas para CircularLinkedList", Color::Yellow);
    CircularLinkedList<LinkedListAscTraits<TX>> clist;
    TestLinkedList(clist, "circularlinkedlist.txt");

    cout << "\n";
    PrintColored(cout, "Pruebas para CircularDoubleLinkedList", Color::Yellow);
    CircularDoubleLinkedList<DoubleLinkedListAscTraits<TX>> cdlist;
    TestLinkedList(cdlist, "circulardoublelinkedlist.txt");
    TestDoubleLinkedListSpecifics(cdlist);
}

template <typename Heap>
void InitHeap(Heap &heap) {
    heap.push(50, 5);
    heap.push(20, 2);
    heap.push(80, 8);
    heap.push(10, 1);
    heap.push(30, 3);
    heap.push(70, 7);
    cout << "Tras inserciones: " << heap << endl;
}

template <typename Heap>
void ExtractHeap(Heap &heap) {
    cout << "Tras extracción: ";
    while (!heap.empty()) {
        auto node = heap.pop();
        cout << node.getValue() << " ";
    }
    cout << endl;
}

template <typename Heap>
void TestHeap(Heap& heap) {
    InitHeap(heap);
    ExtractHeap(heap);
    InitHeap(heap);
    heap.ApplyFunction(AddOne);
    cout << "Tras aplicar AddOne: " << heap << endl;
    TX m = 13;
    heap.ApplyFunction(ModX<TX>, TX(m));
    cout << "Tras aplicar mod " << m << ": " << heap << endl;
    ExtractHeap(heap);
    cout << endl;
}

void DemoHeap() {
    cout << "\n";
    PrintColored(cout, "Pruebas para MinHeap", Color::Yellow);
    MinHeap minHeap;
    TestHeap(minHeap);

    cout << "\n";
    PrintColored(cout, "Pruebas para MaxHeap", Color::Yellow);
    MaxHeap maxHeap;
    TestHeap(maxHeap);
}

template <typename TreeContainer>
void TestBinaryTree(TreeContainer &tree, const string &filename) {
    using Node = typename TreeContainer::Node;
    ofstream(filename, ios::trunc).close();

    // 1. Pruebas de insercion y persistencia
    TestContainer(tree, {{50, 5}, {20, 2}, {80, 8}, {10, 1}, {30, 3}, {70, 7}, {90, 9}}, filename);

    cout << "\nVisualizacion vertical del arbol:" << endl;
    tree.PrintVertical();

    // 2. Recorrido estandar In-Order
    TestTraversal(tree);

    // 3. Pruebas de los 6 recorridos en 1 sola clase de iterador
    cout << "\nPruebas de los 6 recorridos (6-en-1 iteradores):" << endl;
    cout << "1. InOrder   (Forward):  [ "; tree.in_order().call(PrintNode<Node>, cout); cout << "]" << endl;
    cout << "2. InOrder   (Backward): [ "; tree.reverse_in_order().call(PrintNode<Node>, cout); cout << "]" << endl;
    cout << "3. PreOrder  (Forward):  [ "; tree.pre_order().call(PrintNode<Node>, cout); cout << "]" << endl;
    cout << "4. PreOrder  (Backward): [ "; tree.reverse_pre_order().call(PrintNode<Node>, cout); cout << "]" << endl;
    cout << "5. PostOrder (Forward):  [ "; tree.post_order().call(PrintNode<Node>, cout); cout << "]" << endl;
    cout << "6. PostOrder (Backward): [ "; tree.reverse_post_order().call(PrintNode<Node>, cout); cout << "]" << endl;

    // 4. Modificaciones con ApplyFunction
    tree.ApplyFunction(AddOne);
    cout << "\nArbol tras usar AddOne: " << tree << endl;
    tree.PrintVertical();

    tree.ApplyFunction(AddX<TX>, TX(10));
    cout << "Arbol tras usar AddX(10): " << tree << endl;
    tree.PrintVertical();

    // 5. Limpieza
    tree.clear();
    cout << "Arbol luego de usar clear: " << tree << " (empty: " << boolalpha << tree.empty() << ")" << endl;

    // 6. Lectura y deserializacion desde archivo
    TreeContainer new_tree;
    ifstream in(filename);
    in >> new_tree;
    in.close();
    cout << "\nArbol leido desde archivo (" << filename << "): " << new_tree << endl;
    new_tree.PrintVertical();

    tree = new_tree;
    cout << "Arbol tras operator= (copia profunda en Pre-Order): " << tree << endl;

    // 7. Pruebas exhaustivas de remove (eliminacion)
    cout << "\n--- Pruebas de eliminacion (remove) ---" << endl;
    // Caso 1: Eliminar hoja (10)
    tree.remove(10);
    cout << "Tras eliminar 10 (nodo hoja): " << tree << endl;
    tree.PrintVertical();

    // Caso 2: Eliminar nodo con 1 hijo (20)
    tree.remove(20);
    cout << "Tras eliminar 20 (nodo con 1 hijo): " << tree << endl;
    tree.PrintVertical();

    // Caso 3: Eliminar raiz / nodo con 2 hijos (50)
    tree.remove(50);
    cout << "Tras eliminar 50 (raiz con 2 hijos): " << tree << endl;
    tree.PrintVertical();

    // Caso 4: Intentar eliminar un valor inexistente
    try {
        tree.remove(999);
    } catch (const out_of_range &e) {
        cout << "Excepcion esperada al eliminar 999: " << e.what() << endl;
    }
}

void DemoBinaryTree() {
    cout << "\n";
    PrintColored(cout, "Pruebas para BinaryTree ascendente", Color::Yellow);
    BinaryTree<BinaryTreeAscTraits<TX>> asc_tree;
    TestBinaryTree(asc_tree, "binarytree_asc.txt");

    cout << "\n";
    PrintColored(cout, "Pruebas para BinaryTree descendente", Color::Yellow);
    BinaryTree<BinaryTreeDescTraits<TX>> desc_tree;
    TestBinaryTree(desc_tree, "binarytree_desc.txt");
}

template <typename TreeContainer>
void DisplayTreeMetrics(const TreeContainer &tree) {
    cout << "  -> Altura: " << tree.height()
         << " | Balanceado: " << boolalpha << tree.isBalanced()
         << " | Total nodos: " << tree.size() << endl;
}

template <typename TreeContainer>
void RunRotationTest(const string &rotation_name, initializer_list<TX> values) {
    TreeContainer tree;
    cout << "\nProbando caso " << rotation_name << " con inserciones:";
    for (TX val : values) {
        cout << " " << val;
        tree.insert(val, Ref(val));
    }
    cout << endl;
    tree.PrintVertical();
    DisplayTreeMetrics(tree);
}

template <typename TreeContainer>
void TestAVLTree(TreeContainer &tree, const string &filename) {
    // 1. REUTILIZACION TOTAL: Ejecuta la suite completa de Binary Tree sobre AVL
    PrintColored(cout, ">>> Reutilizando suite de Binary Tree sobre AVLTree <<<", Color::Cyan);
    TestBinaryTree(tree, filename);

    // 2. Comprobacion visual de los 4 casos canonicos de rotacion AVL
    cout << "\n======================================================" << endl;
    cout << "   DEMOSTRACION DE LOS 4 CASOS DE ROTACION AVL" << endl;
    cout << "======================================================" << endl;
    RunRotationTest<TreeContainer>("Left-Left (LL) -> Rotacion Derecha Simple", {30, 20, 10});
    RunRotationTest<TreeContainer>("Right-Right (RR) -> Rotacion Izquierda Simple", {10, 20, 30});
    RunRotationTest<TreeContainer>("Left-Right (LR) -> Doble Rotacion (Izq-Der)", {30, 10, 20});
    RunRotationTest<TreeContainer>("Right-Left (RL) -> Doble Rotacion (Der-Izq)", {10, 30, 20});

    // 3. Insercion secuencial (1 al 7):
    // En un BST simple degeneraria en una lista de altura 7. En AVL mantiene altura logaritmica O(log N).
    cout << "\n======================================================" << endl;
    cout << "   INSERCION SECUENCIAL 1..7 (Degeneracion vs Balanceo)" << endl;
    cout << "======================================================" << endl;
    TreeContainer sequential;
    for (TX i = 1; i <= 7; ++i) sequential.insert(i, Ref(i));
    cout << "Arbol resultante: " << sequential << endl;
    sequential.PrintVertical();
    DisplayTreeMetrics(sequential);

    // 4. Pruebas de Semantica de Movimiento y Copia
    cout << "\n--- Semantica de Copia y Movimiento en AVL ---" << endl;
    TreeContainer copied(sequential);
    cout << "Copia profunda: " << copied << endl;
    DisplayTreeMetrics(copied);

    TreeContainer moved(std::move(copied));
    cout << "Tras mover la copia a 'moved': " << moved << endl;
    cout << "Estado de 'copied' post-move (empty): " << boolalpha << copied.empty() << endl;
    DisplayTreeMetrics(moved);

    // 5. Eliminaciones sucesivas que desencadenan rotaciones de rebalanceo
    cout << "\n--- Rebalanceo durante eliminaciones ---" << endl;
    moved.remove(1);
    moved.remove(3);
    moved.remove(2);
    cout << "Tras eliminar 1, 3 y 2: " << moved << endl;
    moved.PrintVertical();
    DisplayTreeMetrics(moved);

    // 6. Prueba de estres con 1,000 elementos
    cout << "\n======================================================" << endl;
    cout << "   PRUEBA DE ESTRES CON 1,000 ELEMENTOS CONCURRENTES" << endl;
    cout << "======================================================" << endl;
    TreeContainer large;
    for (TX i = 1; i <= 1000; ++i) large.insert(i, Ref(i));
    cout << "1,000 nodos insertados secuencialmente:" << endl;
    DisplayTreeMetrics(large);

    // Eliminamos los 500 numeros pares para provocar rebalanceos continuos
    for (TX i = 2; i <= 1000; i += 2) large.remove(i);
    cout << "Tras eliminar los 500 pares:" << endl;
    DisplayTreeMetrics(large);
}

void DemoAVLTree() {
    cout << "\n";
    PrintColored(cout, "Pruebas para AVLTree ascendente", Color::Yellow);
    AVLTree<AVLTreeAscTraits<TX>> asc_tree;
    TestAVLTree(asc_tree, "avltree_asc.txt");

    cout << "\n";
    PrintColored(cout, "Pruebas para AVLTree descendente", Color::Yellow);
    AVLTree<AVLTreeDescTraits<TX>> desc_tree;
    TestAVLTree(desc_tree, "avltree_desc.txt");
}